#include "json.h"

#include <QStringConverter>
#include <array>
#include <charconv>
#include <cmath>

namespace {

QString formatDouble(double value)
{
    if (std::isnan(value))
        return QStringLiteral("NaN");
    if (std::isinf(value))
        return value < 0 ? QStringLiteral("-Infinity") : QStringLiteral("Infinity");

    std::array<char, 64> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                                      std::chars_format::general);
    if (result.ec != std::errc()) {
        QString fallback = QString::number(value, 'g', 17);
        if (!fallback.contains('.') && !fallback.contains('e') && !fallback.contains('E'))
            fallback += QStringLiteral(".0");
        return fallback;
    }

    QString text = QString::fromLatin1(buffer.data(), int(result.ptr - buffer.data()));
    const int e = text.indexOf('e');
    if (e < 0) {
        if (!text.contains('.'))
            text += QStringLiteral(".0");
        return text;
    }
    // Keep Python's lower-case exponent spelling with at least two digits.
    text[e] = QLatin1Char('e');
    int digitStart = e + 1;
    if (digitStart < text.size() && (text[digitStart] == QLatin1Char('+')
                                     || text[digitStart] == QLatin1Char('-'))) {
        ++digitStart;
    }
    if (text.size() - digitStart == 1)
        text.insert(digitStart, QLatin1Char('0'));
    return text;
}

QString escapeString(const QString &value)
{
    QString out;
    out.reserve(value.size() + 2);
    out += QLatin1Char('"');
    for (const QChar ch : value) {
        const ushort code = ch.unicode();
        switch (code) {
        case '"': out += QStringLiteral("\\\""); break;
        case '\\': out += QStringLiteral("\\\\"); break;
        case '\b': out += QStringLiteral("\\b"); break;
        case '\f': out += QStringLiteral("\\f"); break;
        case '\n': out += QStringLiteral("\\n"); break;
        case '\r': out += QStringLiteral("\\r"); break;
        case '\t': out += QStringLiteral("\\t"); break;
        default:
            if (code < 0x20) {
                out += QStringLiteral("\\u%1").arg(code, 4, 16, QLatin1Char('0'));
            } else {
                out += ch;
            }
            break;
        }
    }
    out += QLatin1Char('"');
    return out;
}

class Parser {
public:
    explicit Parser(const QString &text) : m_text(text) {}

    bool parse(Json &out, QString &error)
    {
        skipSpace();
        if (!parseValue(out, 0)) {
            error = m_error;
            return false;
        }
        skipSpace();
        if (m_pos != m_text.size()) {
            error = QStringLiteral("Extra data at position %1").arg(m_pos);
            return false;
        }
        return true;
    }

private:
    const QString &m_text;
    int m_pos = 0;
    QString m_error;

    void skipSpace()
    {
        while (m_pos < m_text.size()) {
            const QChar ch = m_text[m_pos];
            if (ch == QLatin1Char(' ') || ch == QLatin1Char('\t')
                || ch == QLatin1Char('\n') || ch == QLatin1Char('\r')) {
                ++m_pos;
            } else {
                break;
            }
        }
    }

    bool fail(const QString &message)
    {
        if (m_error.isEmpty())
            m_error = message;
        return false;
    }

    bool parseValue(Json &out, int depth)
    {
        if (depth > 512)
            return fail(QStringLiteral("JSON is nested too deeply"));
        skipSpace();
        if (m_pos >= m_text.size())
            return fail(QStringLiteral("Expecting value"));
        const QChar ch = m_text[m_pos];
        if (ch == QLatin1Char('{'))
            return parseObject(out, depth);
        if (ch == QLatin1Char('['))
            return parseArray(out, depth);
        if (ch == QLatin1Char('"')) {
            QString value;
            if (!parseString(value))
                return false;
            out = Json::fromString(value);
            return true;
        }
        if (ch == QLatin1Char('t')) {
            if (!consumeLiteral(QStringLiteral("true")))
                return false;
            out = Json::fromBool(true);
            return true;
        }
        if (ch == QLatin1Char('f')) {
            if (!consumeLiteral(QStringLiteral("false")))
                return false;
            out = Json::fromBool(false);
            return true;
        }
        if (ch == QLatin1Char('n')) {
            if (!consumeLiteral(QStringLiteral("null")))
                return false;
            out = Json::null();
            return true;
        }
        if (ch == QLatin1Char('-') || (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')))
            return parseNumber(out);
        return fail(QStringLiteral("Expecting value at position %1").arg(m_pos));
    }

    bool consumeLiteral(const QString &literal)
    {
        if (m_text.mid(m_pos, literal.size()) != literal)
            return fail(QStringLiteral("Expecting value at position %1").arg(m_pos));
        m_pos += literal.size();
        return true;
    }

    bool parseObject(Json &out, int depth)
    {
        ++m_pos; // {
        Json::Object object;
        skipSpace();
        if (m_pos < m_text.size() && m_text[m_pos] == QLatin1Char('}')) {
            ++m_pos;
            out = Json::fromObject(object);
            return true;
        }
        while (true) {
            skipSpace();
            if (m_pos >= m_text.size() || m_text[m_pos] != QLatin1Char('"'))
                return fail(QStringLiteral("Expecting property name at position %1").arg(m_pos));
            QString key;
            if (!parseString(key))
                return false;
            skipSpace();
            if (m_pos >= m_text.size() || m_text[m_pos] != QLatin1Char(':'))
                return fail(QStringLiteral("Expecting ':' at position %1").arg(m_pos));
            ++m_pos;
            Json value;
            if (!parseValue(value, depth + 1))
                return false;
            bool replaced = false;
            for (auto &item : object) {
                if (item.first == key) {
                    item.second = value;
                    replaced = true;
                    break;
                }
            }
            if (!replaced)
                object.append({key, value});
            skipSpace();
            if (m_pos >= m_text.size())
                return fail(QStringLiteral("Expecting ',' or '}'"));
            const QChar ch = m_text[m_pos++];
            if (ch == QLatin1Char('}'))
                break;
            if (ch != QLatin1Char(','))
                return fail(QStringLiteral("Expecting ',' or '}' at position %1").arg(m_pos - 1));
        }
        out = Json::fromObject(object);
        return true;
    }

    bool parseArray(Json &out, int depth)
    {
        ++m_pos; // [
        Json::Array array;
        skipSpace();
        if (m_pos < m_text.size() && m_text[m_pos] == QLatin1Char(']')) {
            ++m_pos;
            out = Json::fromArray(array);
            return true;
        }
        while (true) {
            Json value;
            if (!parseValue(value, depth + 1))
                return false;
            array.append(value);
            skipSpace();
            if (m_pos >= m_text.size())
                return fail(QStringLiteral("Expecting ',' or ']'"));
            const QChar ch = m_text[m_pos++];
            if (ch == QLatin1Char(']'))
                break;
            if (ch != QLatin1Char(','))
                return fail(QStringLiteral("Expecting ',' or ']' at position %1").arg(m_pos - 1));
        }
        out = Json::fromArray(array);
        return true;
    }

    bool parseHex4(ushort &value)
    {
        if (m_pos + 4 > m_text.size())
            return fail(QStringLiteral("Invalid \\u escape"));
        value = 0;
        for (int i = 0; i < 4; ++i) {
            const QChar ch = m_text[m_pos++];
            ushort digit = 0;
            if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'))
                digit = ushort(ch.unicode() - '0');
            else if (ch >= QLatin1Char('a') && ch <= QLatin1Char('f'))
                digit = ushort(ch.unicode() - 'a' + 10);
            else if (ch >= QLatin1Char('A') && ch <= QLatin1Char('F'))
                digit = ushort(ch.unicode() - 'A' + 10);
            else
                return fail(QStringLiteral("Invalid \\u escape"));
            value = ushort((value << 4) | digit);
        }
        return true;
    }

    bool parseString(QString &out)
    {
        ++m_pos; // opening quote
        out.clear();
        while (m_pos < m_text.size()) {
            const QChar ch = m_text[m_pos++];
            if (ch == QLatin1Char('"'))
                return true;
            if (ch.unicode() < 0x20)
                return fail(QStringLiteral("Invalid control character in string"));
            if (ch != QLatin1Char('\\')) {
                out += ch;
                continue;
            }
            if (m_pos >= m_text.size())
                return fail(QStringLiteral("Unterminated escape"));
            const QChar esc = m_text[m_pos++];
            switch (esc.unicode()) {
            case '"': out += QLatin1Char('"'); break;
            case '\\': out += QLatin1Char('\\'); break;
            case '/': out += QLatin1Char('/'); break;
            case 'b': out += QLatin1Char('\b'); break;
            case 'f': out += QLatin1Char('\f'); break;
            case 'n': out += QLatin1Char('\n'); break;
            case 'r': out += QLatin1Char('\r'); break;
            case 't': out += QLatin1Char('\t'); break;
            case 'u': {
                ushort code = 0;
                if (!parseHex4(code))
                    return false;
                if (code >= 0xD800 && code <= 0xDBFF && m_pos + 1 < m_text.size()
                    && m_text[m_pos] == QLatin1Char('\\')
                    && m_text[m_pos + 1] == QLatin1Char('u')) {
                    const int save = m_pos;
                    m_pos += 2;
                    ushort low = 0;
                    if (!parseHex4(low))
                        return false;
                    if (low >= 0xDC00 && low <= 0xDFFF) {
                        const uint combined = 0x10000u
                            + ((uint(code) - 0xD800u) << 10)
                            + (uint(low) - 0xDC00u);
                        out += QChar::fromUcs4(combined);
                    } else {
                        m_pos = save;
                        out += QChar(code);
                    }
                } else {
                    out += QChar(code);
                }
                break;
            }
            default:
                return fail(QStringLiteral("Invalid escape sequence"));
            }
        }
        return fail(QStringLiteral("Unterminated string"));
    }

    bool parseNumber(Json &out)
    {
        const int start = m_pos;
        if (m_text[m_pos] == QLatin1Char('-'))
            ++m_pos;
        if (m_pos >= m_text.size())
            return fail(QStringLiteral("Expecting value at position %1").arg(start));
        if (m_text[m_pos] == QLatin1Char('0')) {
            ++m_pos;
        } else if (m_text[m_pos] >= QLatin1Char('1') && m_text[m_pos] <= QLatin1Char('9')) {
            while (m_pos < m_text.size() && m_text[m_pos] >= QLatin1Char('0')
                   && m_text[m_pos] <= QLatin1Char('9')) {
                ++m_pos;
            }
        } else {
            return fail(QStringLiteral("Expecting value at position %1").arg(start));
        }
        bool isDouble = false;
        if (m_pos < m_text.size() && m_text[m_pos] == QLatin1Char('.')) {
            isDouble = true;
            ++m_pos;
            const int digits = m_pos;
            while (m_pos < m_text.size() && m_text[m_pos] >= QLatin1Char('0')
                   && m_text[m_pos] <= QLatin1Char('9')) {
                ++m_pos;
            }
            if (m_pos == digits)
                return fail(QStringLiteral("Invalid number at position %1").arg(start));
        }
        if (m_pos < m_text.size()
            && (m_text[m_pos] == QLatin1Char('e') || m_text[m_pos] == QLatin1Char('E'))) {
            isDouble = true;
            ++m_pos;
            if (m_pos < m_text.size()
                && (m_text[m_pos] == QLatin1Char('+') || m_text[m_pos] == QLatin1Char('-'))) {
                ++m_pos;
            }
            const int digits = m_pos;
            while (m_pos < m_text.size() && m_text[m_pos] >= QLatin1Char('0')
                   && m_text[m_pos] <= QLatin1Char('9')) {
                ++m_pos;
            }
            if (m_pos == digits)
                return fail(QStringLiteral("Invalid number at position %1").arg(start));
        }
        const QString token = m_text.mid(start, m_pos - start);
        if (isDouble) {
            bool ok = false;
            const double value = token.toDouble(&ok);
            if (!ok)
                return fail(QStringLiteral("Invalid number at position %1").arg(start));
            out = Json::fromDouble(value);
            return true;
        }
        bool ok = false;
        const qlonglong value = token.toLongLong(&ok);
        if (ok) {
            out = Json::fromInt(value);
            return true;
        }
        bool doubleOk = false;
        const double fallback = token.toDouble(&doubleOk);
        if (!doubleOk)
            return fail(QStringLiteral("Invalid number at position %1").arg(start));
        out = Json::fromDouble(fallback);
        return true;
    }
};

} // namespace

Json::Json() = default;

Json Json::null()
{
    return Json();
}

Json Json::fromBool(bool value)
{
    Json json;
    json.m_type = Type::Bool;
    json.m_bool = value;
    return json;
}

Json Json::fromInt(qint64 value)
{
    Json json;
    json.m_type = Type::Int;
    json.m_int = value;
    return json;
}

Json Json::fromDouble(double value)
{
    Json json;
    json.m_type = Type::Double;
    json.m_double = value;
    return json;
}

Json Json::fromString(const QString &value)
{
    Json json;
    json.m_type = Type::String;
    json.m_string = value;
    return json;
}

Json Json::fromArray(const Array &value)
{
    Json json;
    json.m_type = Type::Array;
    json.m_array = value;
    return json;
}

Json Json::fromObject(const Object &value)
{
    Json json;
    json.m_type = Type::Object;
    json.m_object = value;
    return json;
}

double Json::toDouble() const
{
    if (m_type == Type::Int)
        return double(m_int);
    if (m_type == Type::Double)
        return m_double;
    return 0.0;
}

int Json::size() const
{
    if (m_type == Type::Array)
        return m_array.size();
    if (m_type == Type::Object)
        return m_object.size();
    if (m_type == Type::String)
        return m_string.size();
    return 0;
}

bool Json::isEmpty() const
{
    if (m_type == Type::Array)
        return m_array.isEmpty();
    if (m_type == Type::Object)
        return m_object.isEmpty();
    if (m_type == Type::String)
        return m_string.isEmpty();
    return m_type == Type::Null;
}

bool Json::truthy() const
{
    switch (m_type) {
    case Type::Null: return false;
    case Type::Bool: return m_bool;
    case Type::Int: return m_int != 0;
    case Type::Double: return m_double != 0.0;
    case Type::String: return !m_string.isEmpty();
    case Type::Array: return !m_array.isEmpty();
    case Type::Object: return !m_object.isEmpty();
    }
    return false;
}

Json *Json::find(const QString &key)
{
    if (m_type != Type::Object)
        return nullptr;
    for (auto &item : m_object) {
        if (item.first == key)
            return &item.second;
    }
    return nullptr;
}

const Json *Json::find(const QString &key) const
{
    if (m_type != Type::Object)
        return nullptr;
    for (const auto &item : m_object) {
        if (item.first == key)
            return &item.second;
    }
    return nullptr;
}

bool Json::contains(const QString &key) const
{
    return find(key) != nullptr;
}

Json Json::value(const QString &key, const Json &fallback) const
{
    const Json *found = find(key);
    return found ? *found : fallback;
}

void Json::set(const QString &key, const Json &value)
{
    if (m_type != Type::Object) {
        m_type = Type::Object;
        m_object.clear();
    }
    for (auto &item : m_object) {
        if (item.first == key) {
            item.second = value;
            return;
        }
    }
    m_object.append({key, value});
}

bool Json::remove(const QString &key)
{
    if (m_type != Type::Object)
        return false;
    for (int i = 0; i < m_object.size(); ++i) {
        if (m_object[i].first == key) {
            m_object.removeAt(i);
            return true;
        }
    }
    return false;
}

void Json::append(const Json &value)
{
    if (m_type != Type::Array) {
        m_type = Type::Array;
        m_array.clear();
    }
    m_array.append(value);
}

void Json::removeAt(int index)
{
    if (m_type == Type::Array && index >= 0 && index < m_array.size())
        m_array.removeAt(index);
}

bool Json::operator==(const Json &other) const
{
    if (m_type != other.m_type)
        return false;
    switch (m_type) {
    case Type::Null: return true;
    case Type::Bool: return m_bool == other.m_bool;
    case Type::Int: return m_int == other.m_int;
    case Type::Double: return m_double == other.m_double;
    case Type::String: return m_string == other.m_string;
    case Type::Array: return m_array == other.m_array;
    case Type::Object: return m_object == other.m_object;
    }
    return false;
}

bool Json::parse(const QByteArray &data, Json &out, QString *error)
{
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString text = decoder.decode(data);
    if (decoder.hasError()) {
        if (error)
            *error = QStringLiteral("Invalid UTF-8");
        return false;
    }
    return parse(text, out, error);
}

bool Json::parse(const QString &text, Json &out, QString *error)
{
    Parser parser(text);
    QString message;
    if (!parser.parse(out, message)) {
        if (error)
            *error = message;
        return false;
    }
    return true;
}

QString Json::dump(int indent) const
{
    QString out;
    write(out, indent, 0);
    return out;
}

void Json::write(QString &out, int indent, int level) const
{
    const bool pretty = indent >= 0;
    const QString pad = pretty ? QString(indent * (level + 1), QLatin1Char(' ')) : QString();
    const QString closePad = pretty ? QString(indent * level, QLatin1Char(' ')) : QString();

    switch (m_type) {
    case Type::Null:
        out += QStringLiteral("null");
        break;
    case Type::Bool:
        out += m_bool ? QStringLiteral("true") : QStringLiteral("false");
        break;
    case Type::Int:
        out += QString::number(m_int);
        break;
    case Type::Double:
        out += formatDouble(m_double);
        break;
    case Type::String:
        out += escapeString(m_string);
        break;
    case Type::Array:
        if (m_array.isEmpty()) {
            out += QStringLiteral("[]");
            break;
        }
        out += QLatin1Char('[');
        for (int i = 0; i < m_array.size(); ++i) {
            if (pretty) {
                out += QLatin1Char('\n');
                out += pad;
            }
            m_array[i].write(out, indent, level + 1);
            if (i + 1 < m_array.size())
                out += pretty ? QStringLiteral(",") : QStringLiteral(", ");
        }
        if (pretty) {
            out += QLatin1Char('\n');
            out += closePad;
        }
        out += QLatin1Char(']');
        break;
    case Type::Object:
        if (m_object.isEmpty()) {
            out += QStringLiteral("{}");
            break;
        }
        out += QLatin1Char('{');
        for (int i = 0; i < m_object.size(); ++i) {
            if (pretty) {
                out += QLatin1Char('\n');
                out += pad;
            }
            out += escapeString(m_object[i].first);
            out += pretty ? QStringLiteral(": ") : QStringLiteral(": ");
            m_object[i].second.write(out, indent, level + 1);
            if (i + 1 < m_object.size())
                out += pretty ? QStringLiteral(",") : QStringLiteral(", ");
        }
        if (pretty) {
            out += QLatin1Char('\n');
            out += closePad;
        }
        out += QLatin1Char('}');
        break;
    }
}

QString pyString(const Json &value)
{
    switch (value.type()) {
    case Json::Type::Null: return QStringLiteral("None");
    case Json::Type::Bool: return value.toBool() ? QStringLiteral("True") : QStringLiteral("False");
    case Json::Type::Int: return QString::number(value.toInt());
    case Json::Type::Double: return formatDouble(value.toDouble());
    case Json::Type::String: return value.toString();
    case Json::Type::Array: {
        QStringList parts;
        for (const Json &item : value.array())
            parts.append(pyString(item));
        return QLatin1Char('[') + parts.join(QStringLiteral(", ")) + QLatin1Char(']');
    }
    case Json::Type::Object: {
        QStringList parts;
        for (const auto &item : value.object())
            parts.append(QLatin1Char('\'') + item.first + QStringLiteral("': ") + pyString(item.second));
        return QLatin1Char('{') + parts.join(QStringLiteral(", ")) + QLatin1Char('}');
    }
    }
    return QString();
}

QString jsonCompact(const Json &value)
{
    return value.dump(-1);
}

QString formatG(double value)
{
    const QString text = QString::number(value, 'g', 6);
    return text;
}
