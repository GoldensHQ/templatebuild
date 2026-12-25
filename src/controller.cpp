#include "controller.h"

#include "archive.h"
#include "golden.h"
#include "tweaklistmodel.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {

const QString MANAGED_PATH =
    QStringLiteral("/var/Managed Preferences/mobile/com.apple.springboard.plist");

Json objectFromItems(const Json::Object &items)
{
    Json object = Json::fromObject();
    for (const auto &item : items)
        object.set(item.first, item.second);
    return object;
}

QString plural(int count, const QString &word)
{
    return QStringLiteral("%1 %2%3").arg(count).arg(word)
        .arg(count == 1 ? QString() : QStringLiteral("s"));
}

} // namespace

Controller::Controller(QObject *parent)
    : QObject(parent)
    , m_model(new TweakListModel(this))
    , m_config(Json::fromObject())
    , m_status(QStringLiteral("Ready"))
    , m_goldenAvailable(golden::available())
    , m_title(QStringLiteral("Untitled Template"))
    , m_format(QStringLiteral("3"))
{
    refresh();
    validate();
}

int Controller::defaultOnCount() const
{
    int count = 0;
    for (const Json &tweak : m_tweaks) {
        if (tweak.isObject() && tweak.value(QStringLiteral("default"), Json::fromBool(false)).truthy())
            ++count;
    }
    return count;
}

QString Controller::selLabel() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QString();
    return pyString(tweak->value(QStringLiteral("label"), Json::fromString(QString())));
}

QString Controller::selId() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QString();
    return pyString(tweak->value(QStringLiteral("id"), Json::fromString(QString())));
}

QString Controller::selDescription() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QString();
    return pyString(tweak->value(QStringLiteral("description"), Json::fromString(QString())));
}

bool Controller::selDefault() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return false;
    return tweak->value(QStringLiteral("default"), Json::fromBool(false)).truthy();
}

QString Controller::selMinVersion() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QString();
    return pyString(tweak->value(QStringLiteral("min_version"), Json::fromString(QString())));
}

QString Controller::selMaxVersion() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QString();
    return pyString(tweak->value(QStringLiteral("max_version"), Json::fromString(QString())));
}

QString Controller::selRisk() const
{
    const Json *tweak = selectedTweak();
    if (tweak && !tweak->isEmpty())
        return validation::riskLabel(*tweak);
    return QStringLiteral("Low");
}

int Controller::selWritesOffCount() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return 0;
    const Json writes = tweak->value(QStringLiteral("writes_off"));
    return writes.isArray() ? writes.size() : 0;
}

QString Controller::selControlType() const
{
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return QStringLiteral("switch");
    const Json control = tweak->value(QStringLiteral("control"));
    if (!control.isObject())
        return QStringLiteral("switch");
    return pyString(control.value(QStringLiteral("type"), Json::fromString(QStringLiteral("switch"))));
}

QString Controller::selCtrlMin() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QStringLiteral("0");
    return pyString(control.value(QStringLiteral("min"), Json::fromInt(0)));
}

QString Controller::selCtrlMax() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QStringLiteral("1");
    return pyString(control.value(QStringLiteral("max"), Json::fromInt(1)));
}

QString Controller::selCtrlStep() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QStringLiteral("0.1");
    return pyString(control.value(QStringLiteral("step"), Json::fromDouble(0.1)));
}

QString Controller::selCtrlDefault() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QString();
    return pyString(control.value(QStringLiteral("default"), Json::fromString(QString())));
}

QString Controller::selCtrlMaxLength() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QStringLiteral("200");
    return pyString(control.value(QStringLiteral("max_length"), Json::fromInt(200)));
}

QString Controller::selChoices() const
{
    const Json *tweak = selectedTweak();
    const Json control = (tweak && tweak->isObject()) ? tweak->value(QStringLiteral("control"))
                                                       : Json();
    if (!control.isObject())
        return QString();
    const Json choices = control.value(QStringLiteral("choices"));
    if (!choices.isArray())
        return QString();
    QStringList lines;
    for (const Json &choice : choices.array()) {
        if (!choice.isObject())
            continue;
        const QString label = pyString(
            choice.value(QStringLiteral("label"), Json::fromString(QString())));
        const QString value = jsonCompact(choice.value(QStringLiteral("value")));
        lines.append(QStringLiteral("%1 = %2").arg(label, value));
    }
    return lines.join(QLatin1Char('\n'));
}

QVariantList Controller::issues() const
{
    QVariantList list;
    list.reserve(m_issues.size());
    for (const validation::Issue &issue : m_issues)
        list.append(issue.toVariant());
    return list;
}

int Controller::errorCount() const
{
    int count = 0;
    for (const validation::Issue &issue : m_issues) {
        if (issue.severity == QStringLiteral("error"))
            ++count;
    }
    return count;
}

int Controller::warningCount() const
{
    int count = 0;
    for (const validation::Issue &issue : m_issues) {
        if (issue.severity == QStringLiteral("warning"))
            ++count;
    }
    return count;
}

QString Controller::fileName() const
{
    return m_hasPath && !m_path.isEmpty() ? QFileInfo(m_path).fileName()
                                          : QStringLiteral("Unsaved template");
}

void Controller::refresh()
{
    QVariantList rows;
    rows.reserve(m_tweaks.size());
    for (const Json &tweak : m_tweaks) {
        if (!tweak.isObject())
            continue;
        const Json control = tweak.value(QStringLiteral("control"));
        const Json ctrl = control.isObject() ? control : Json::fromObject();
        QVariantMap row;
        row.insert(QStringLiteral("id"),
                   pyString(tweak.value(QStringLiteral("id"), Json::fromString(QString()))));
        row.insert(QStringLiteral("label"),
                   pyString(tweak.value(QStringLiteral("label"),
                                        Json::fromString(QStringLiteral("Untitled tweak")))));
        row.insert(QStringLiteral("description"),
                   pyString(tweak.value(QStringLiteral("description"), Json::fromString(QString()))));
        row.insert(QStringLiteral("kind"),
                   pyString(ctrl.value(QStringLiteral("type"), Json::fromString(QStringLiteral("switch")))));
        row.insert(QStringLiteral("defaultOn"),
                   tweak.value(QStringLiteral("default"), Json::fromBool(false)).truthy());
        row.insert(QStringLiteral("pathSummary"), validation::pathSummary(tweak));
        row.insert(QStringLiteral("risk"), validation::riskLabel(tweak));
        row.insert(QStringLiteral("riskLevel"), validation::tweakRisk(tweak));
        row.insert(QStringLiteral("minVersion"),
                   pyString(tweak.value(QStringLiteral("min_version"), Json::fromString(QString()))));
        row.insert(QStringLiteral("maxVersion"),
                   pyString(tweak.value(QStringLiteral("max_version"), Json::fromString(QString()))));
        row.insert(QStringLiteral("controlSummary"), controlSummary(tweak));
        rows.append(row);
    }
    m_model->reset(rows);
}

Json Controller::configDict() const
{
    Json config = m_config.isObject() ? m_config : Json::fromObject();
    config.set(QStringLiteral("title"), Json::fromString(m_title));
    config.set(QStringLiteral("author"), Json::fromString(m_author));
    config.set(QStringLiteral("description"), Json::fromString(m_description));
    config.set(QStringLiteral("format_version"), Json::fromString(m_format));
    config.set(QStringLiteral("tweaks"), Json::fromArray(m_tweaks));
    return config;
}

void Controller::validate()
{
    m_issues = validation::validateConfig(configDict(), m_files);
    emit issuesChanged();
}

void Controller::touch(bool model, bool selected)
{
    m_dirty = true;
    emit dirtyChanged();
    if (model) {
        refresh();
        emit tweaksChanged();
    }
    if (selected)
        emit selectedChanged();
    m_goldenStatus.clear();
    emit goldenChanged();
    validate();
}

Json *Controller::selectedTweak()
{
    if (m_selected >= 0 && m_selected < m_tweaks.size())
        return &m_tweaks[m_selected];
    return nullptr;
}

const Json *Controller::selectedTweak() const
{
    if (hasSelection())
        return &m_tweaks[m_selected];
    return nullptr;
}

void Controller::setStatus(const QString &text)
{
    m_status = text;
    emit statusChanged();
}

Json *Controller::writeList(bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return nullptr;
    const QString key = off ? QStringLiteral("writes_off") : QStringLiteral("writes");
    Json *writes = tweak->find(key);
    if (!writes || !writes->isArray()) {
        tweak->set(key, Json::fromArray());
        writes = tweak->find(key);
    }
    return writes;
}

QVariantList Controller::writesByState(bool off) const
{
    QVariantList result;
    const Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return result;
    const Json writes = tweak->value(off ? QStringLiteral("writes_off")
                                         : QStringLiteral("writes"));
    if (!writes.isArray())
        return result;
    for (int index = 0; index < writes.size(); ++index) {
        const Json &write = writes.array()[index];
        if (!write.isObject())
            continue;
        QVariantMap item;
        item.insert(QStringLiteral("index"), index);
        item.insert(QStringLiteral("type"),
                    pyString(write.value(QStringLiteral("type"), Json::fromString(QStringLiteral("plist")))));
        item.insert(QStringLiteral("path"),
                    pyString(write.value(QStringLiteral("path"), Json::fromString(QString()))));
        const qint64 owner = toPythonInt(write.value(QStringLiteral("owner"), Json::fromInt(501)),
                                         nullptr, 501);
        item.insert(QStringLiteral("owner"), int(owner));
        item.insert(QStringLiteral("source"),
                    pyString(write.value(QStringLiteral("source"), Json::fromString(QString()))));
        item.insert(QStringLiteral("risk"),
                    validation::riskLabelForLevel(validation::writeRisk(write)));
        QVariantList values;
        const Json valueMap = write.value(QStringLiteral("values"));
        if (valueMap.isObject()) {
            for (const auto &entry : valueMap.object()) {
                QVariantMap valueRow;
                valueRow.insert(QStringLiteral("key"), entry.first);
                valueRow.insert(QStringLiteral("valueText"), jsonCompact(entry.second));
                values.append(valueRow);
            }
        }
        item.insert(QStringLiteral("values"), values);
        result.append(item);
    }
    return result;
}

QString Controller::slug(const QString &text)
{
    const QString lower = text.toLower();
    QString out;
    bool pendingDash = false;
    bool has = false;
    for (const QChar ch : lower) {
        const ushort code = ch.unicode();
        const bool valid = (code >= 'a' && code <= 'z') || (code >= '0' && code <= '9')
            || code == '_' || code == '.' || code == '-';
        if (valid) {
            if (pendingDash && has)
                out += QLatin1Char('-');
            pendingDash = false;
            out += ch;
            has = true;
        } else {
            pendingDash = true;
        }
    }
    while (out.startsWith(QLatin1Char('-')))
        out.remove(0, 1);
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    out = out.left(40);
    return out.isEmpty() ? QStringLiteral("tweak") : out;
}

QString Controller::controlSummary(const Json &tweak)
{
    const Json control = tweak.isObject() ? tweak.value(QStringLiteral("control")) : Json();
    if (!control.isObject())
        return QString();
    const Json kindValue = control.value(QStringLiteral("type"));
    const QString kind = kindValue.isString() ? kindValue.toString() : QString();
    if (kind == QStringLiteral("slider")) {
        Json value = control.value(QStringLiteral("default"), Json::fromInt(0));
        if (!control.contains(QStringLiteral("default"))) {
            value = control.value(QStringLiteral("min"), Json::fromInt(0));
        }
        double number = 0.0;
        if (toPythonDouble(value, number))
            return formatG(number);
        return pyString(value);
    }
    if (kind == QStringLiteral("text")) {
        const Json value = control.value(QStringLiteral("default"), Json::fromString(QString()));
        return value.truthy() ? pyString(value) : QStringLiteral("Empty");
    }
    if (kind == QStringLiteral("choice")) {
        const Json choices = control.value(QStringLiteral("choices"));
        const Json index = control.value(QStringLiteral("default"), Json::fromInt(0));
        if (choices.isArray() && index.isInt() && index.toInt() >= 0
            && index.toInt() < choices.size()) {
            const Json choice = choices.array()[int(index.toInt())];
            if (choice.isObject()) {
                const Json label = choice.value(QStringLiteral("label"), Json::fromString(QString()));
                const Json value = choice.value(QStringLiteral("value"), Json::fromString(QString()));
                const Json chosen = label.truthy() ? label
                                                   : (value.truthy() ? value : Json::fromString(QString()));
                return pyString(chosen);
            }
        }
    }
    return QString();
}

Json Controller::parseValue(const QString &text)
{
    const QString stripped = text.trimmed();
    if (stripped.isEmpty())
        return Json::fromString(QString());
    Json parsed;
    if (Json::parse(stripped, parsed))
        return parsed;
    return Json::fromString(stripped);
}

QString Controller::localPathFromUrl(const QVariant &url)
{
    if (url.typeId() == QMetaType::QUrl) {
        const QUrl parsed = url.toUrl();
        const QString local = parsed.toLocalFile();
        if (!local.isEmpty())
            return local;
        return url.toString();
    }
    const QString raw = url.toString();
    const QUrl parsed(raw);
    const QString local = parsed.toLocalFile();
    if (!local.isEmpty())
        return local;
    return raw;
}

bool Controller::toPythonDouble(const Json &value, double &out)
{
    if (value.isInt()) {
        out = double(value.toInt());
        return true;
    }
    if (value.isDouble()) {
        out = value.toDouble();
        return true;
    }
    if (value.isBool()) {
        out = value.toBool() ? 1.0 : 0.0;
        return true;
    }
    if (value.isString()) {
        bool ok = false;
        const double parsed = value.toString().trimmed().toDouble(&ok);
        if (ok) {
            out = parsed;
            return true;
        }
    }
    return false;
}

qint64 Controller::toPythonInt(const Json &value, bool *ok, qint64 fallback)
{
    if (ok)
        *ok = true;
    if (value.isInt())
        return value.toInt();
    if (value.isBool())
        return value.toBool() ? 1 : 0;
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (std::isfinite(number))
            return qint64(number);
    }
    if (value.isString()) {
        bool parsed = false;
        const qint64 number = value.toString().trimmed().toLongLong(&parsed);
        if (parsed)
            return number;
    }
    if (ok)
        *ok = false;
    return fallback;
}

Json Controller::numberFromDouble(double value)
{
    if (std::isfinite(value) && std::floor(value) == value && value >= -9.0e18 && value <= 9.0e18)
        return Json::fromInt(qint64(value));
    return Json::fromDouble(value);
}

Json Controller::normalise(Json tweak) const
{
    if (!tweak.isObject())
        tweak = Json::fromObject();
    if (!tweak.contains(QStringLiteral("id")))
        tweak.set(QStringLiteral("id"), Json::fromString(QString()));
    if (!tweak.contains(QStringLiteral("label")))
        tweak.set(QStringLiteral("label"), Json::fromString(QString()));
    if (!tweak.contains(QStringLiteral("description")))
        tweak.set(QStringLiteral("description"), Json::fromString(QString()));
    if (!tweak.contains(QStringLiteral("default")))
        tweak.set(QStringLiteral("default"), Json::fromBool(false));
    if (!tweak.contains(QStringLiteral("writes")))
        tweak.set(QStringLiteral("writes"), Json::fromArray());
    return tweak;
}

void Controller::setMeta(const QString &field, const QString &value)
{
    if (field == QStringLiteral("title"))
        m_title = value;
    else if (field == QStringLiteral("author"))
        m_author = value;
    else if (field == QStringLiteral("description"))
        m_description = value;
    else
        return;
    emit metaChanged();
    touch();
}

void Controller::addTweak(const QString &kind)
{
    const bool known = kind == QStringLiteral("switch") || kind == QStringLiteral("slider")
        || kind == QStringLiteral("text") || kind == QStringLiteral("choice");
    const QString actual = known ? kind : QStringLiteral("switch");
    const QString baseId = slug(QStringLiteral("new-") + actual);
    QString tweakId = baseId;
    int number = 1;
    QSet<QString> existing;
    for (const Json &tweak : m_tweaks) {
        const Json id = tweak.isObject() ? tweak.value(QStringLiteral("id")) : Json();
        if (id.isString())
            existing.insert(id.toString());
    }
    while (existing.contains(tweakId)) {
        ++number;
        tweakId = QStringLiteral("%1-%2").arg(baseId).arg(number);
    }
    QString label;
    if (actual == QStringLiteral("switch"))
        label = QStringLiteral("New Switch");
    else if (actual == QStringLiteral("slider"))
        label = QStringLiteral("New Slider");
    else if (actual == QStringLiteral("text"))
        label = QStringLiteral("New Text");
    else
        label = QStringLiteral("New Choice");

    Json tweak = Json::fromObject();
    tweak.set(QStringLiteral("id"), Json::fromString(tweakId));
    tweak.set(QStringLiteral("label"), Json::fromString(label));
    tweak.set(QStringLiteral("description"), Json::fromString(QString()));
    tweak.set(QStringLiteral("default"), Json::fromBool(false));

    Json values = Json::fromObject();
    values.set(QStringLiteral("YourKey"), Json::fromBool(true));
    if (actual != QStringLiteral("switch"))
        values.set(QStringLiteral("YourKey"), Json::fromString(QStringLiteral("$value")));
    Json write = Json::fromObject();
    write.set(QStringLiteral("type"), Json::fromString(QStringLiteral("plist")));
    write.set(QStringLiteral("path"), Json::fromString(MANAGED_PATH));
    write.set(QStringLiteral("values"), values);
    Json writes = Json::fromArray();
    writes.append(write);
    tweak.set(QStringLiteral("writes"), writes);

    if (actual == QStringLiteral("slider")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("slider")));
        control.set(QStringLiteral("min"), Json::fromInt(0));
        control.set(QStringLiteral("max"), Json::fromInt(1));
        control.set(QStringLiteral("step"), Json::fromDouble(0.1));
        control.set(QStringLiteral("default"), Json::fromDouble(0.5));
        tweak.set(QStringLiteral("control"), control);
    } else if (actual == QStringLiteral("text")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("text")));
        control.set(QStringLiteral("default"), Json::fromString(QString()));
        control.set(QStringLiteral("max_length"), Json::fromInt(200));
        tweak.set(QStringLiteral("control"), control);
    } else if (actual == QStringLiteral("choice")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("choice")));
        control.set(QStringLiteral("default"), Json::fromInt(0));
        Json choice1 = Json::fromObject();
        choice1.set(QStringLiteral("label"), Json::fromString(QStringLiteral("Option 1")));
        choice1.set(QStringLiteral("value"), Json::fromInt(1));
        Json choice2 = Json::fromObject();
        choice2.set(QStringLiteral("label"), Json::fromString(QStringLiteral("Option 2")));
        choice2.set(QStringLiteral("value"), Json::fromInt(2));
        Json choices = Json::fromArray();
        choices.append(choice1);
        choices.append(choice2);
        control.set(QStringLiteral("choices"), choices);
        tweak.set(QStringLiteral("control"), control);
    } else {
        Json offValues = Json::fromObject();
        offValues.set(QStringLiteral("YourKey"), Json::fromBool(false));
        Json offWrite = Json::fromObject();
        offWrite.set(QStringLiteral("type"), Json::fromString(QStringLiteral("plist")));
        offWrite.set(QStringLiteral("path"), Json::fromString(MANAGED_PATH));
        offWrite.set(QStringLiteral("values"), offValues);
        Json offWrites = Json::fromArray();
        offWrites.append(offWrite);
        tweak.set(QStringLiteral("writes_off"), offWrites);
    }

    m_tweaks.append(tweak);
    m_selected = m_tweaks.size() - 1;
    emit selectedChanged();
    touch(true);
    setStatus(QStringLiteral("Added %1").arg(label.toLower()));
}

void Controller::selectTweak(int index)
{
    if (index == m_selected)
        return;
    m_selected = (index >= 0 && index < m_tweaks.size()) ? index : -1;
    emit selectedChanged();
}

void Controller::removeTweak(int index)
{
    if (index < 0 || index >= m_tweaks.size())
        return;
    const QString label = m_tweaks[index].isObject()
        ? pyString(m_tweaks[index].value(QStringLiteral("label"),
                                         Json::fromString(QStringLiteral("tweak"))))
        : QStringLiteral("tweak");
    m_tweaks.removeAt(index);
    if (m_selected == index)
        m_selected = int(std::min<qsizetype>(index, m_tweaks.size() - 1));
    else if (m_selected > index)
        --m_selected;
    emit selectedChanged();
    touch(true);
    setStatus(QStringLiteral("Removed %1").arg(label));
}

void Controller::moveTweak(int index, int delta)
{
    const int target = index + delta;
    if (index < 0 || index >= m_tweaks.size() || target < 0 || target >= m_tweaks.size())
        return;
    std::swap(m_tweaks[index], m_tweaks[target]);
    m_selected = target;
    emit selectedChanged();
    touch(true);
}

void Controller::setSelectedText(const QString &field, const QString &value)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    if (field != QStringLiteral("label") && field != QStringLiteral("id")
        && field != QStringLiteral("description") && field != QStringLiteral("min_version")
        && field != QStringLiteral("max_version")) {
        return;
    }
    tweak->set(field, Json::fromString(value));
    emit selectedChanged();
    touch(true);
}

void Controller::setSelectedDefault(bool value)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    tweak->set(QStringLiteral("default"), Json::fromBool(value));
    emit selectedChanged();
    touch(true);
}

void Controller::setControlType(const QString &kind)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    if (kind == QStringLiteral("switch")) {
        tweak->remove(QStringLiteral("control"));
    } else if (kind == QStringLiteral("slider")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("slider")));
        control.set(QStringLiteral("min"), Json::fromInt(0));
        control.set(QStringLiteral("max"), Json::fromInt(1));
        control.set(QStringLiteral("step"), Json::fromDouble(0.1));
        control.set(QStringLiteral("default"), Json::fromDouble(0.5));
        tweak->set(QStringLiteral("control"), control);
    } else if (kind == QStringLiteral("text")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("text")));
        control.set(QStringLiteral("default"), Json::fromString(QString()));
        control.set(QStringLiteral("max_length"), Json::fromInt(200));
        tweak->set(QStringLiteral("control"), control);
    } else if (kind == QStringLiteral("choice")) {
        Json control = Json::fromObject();
        control.set(QStringLiteral("type"), Json::fromString(QStringLiteral("choice")));
        control.set(QStringLiteral("default"), Json::fromInt(0));
        Json choice1 = Json::fromObject();
        choice1.set(QStringLiteral("label"), Json::fromString(QStringLiteral("Option 1")));
        choice1.set(QStringLiteral("value"), Json::fromInt(1));
        Json choice2 = Json::fromObject();
        choice2.set(QStringLiteral("label"), Json::fromString(QStringLiteral("Option 2")));
        choice2.set(QStringLiteral("value"), Json::fromInt(2));
        Json choices = Json::fromArray();
        choices.append(choice1);
        choices.append(choice2);
        control.set(QStringLiteral("choices"), choices);
        tweak->set(QStringLiteral("control"), control);
    } else {
        return;
    }
    emit selectedChanged();
    touch(true);
}

void Controller::setControlNumber(const QString &field, const QString &text)
{
    Json *tweak = selectedTweak();
    Json *control = (tweak && tweak->isObject()) ? tweak->find(QStringLiteral("control")) : nullptr;
    if (!control || !control->isObject())
        return;
    if (field != QStringLiteral("min") && field != QStringLiteral("max")
        && field != QStringLiteral("step")) {
        return;
    }
    bool ok = false;
    const double value = text.trimmed().toDouble(&ok);
    if (!ok) {
        setStatus(QStringLiteral("%1 must be a number").arg(field));
        return;
    }
    control->set(field, numberFromDouble(value));
    emit selectedChanged();
    touch();
}

void Controller::setControlDefault(const QString &text)
{
    Json *tweak = selectedTweak();
    Json *control = (tweak && tweak->isObject()) ? tweak->find(QStringLiteral("control")) : nullptr;
    if (!control || !control->isObject())
        return;
    const Json type = control->value(QStringLiteral("type"));
    if (type.isString() && type.toString() == QStringLiteral("text")) {
        const qint64 limit = toPythonInt(control->value(QStringLiteral("max_length"), Json::fromInt(200)),
                                         nullptr, 200);
        const int clipped = int(qBound<qint64>(0, limit, text.size()));
        control->set(QStringLiteral("default"), Json::fromString(text.left(clipped)));
    } else {
        bool ok = false;
        const double value = text.trimmed().toDouble(&ok);
        if (!ok) {
            setStatus(QStringLiteral("The default must be a number"));
            return;
        }
        control->set(QStringLiteral("default"), numberFromDouble(value));
    }
    emit selectedChanged();
    touch();
}

void Controller::setMaxLength(const QString &text)
{
    Json *tweak = selectedTweak();
    Json *control = (tweak && tweak->isObject()) ? tweak->find(QStringLiteral("control")) : nullptr;
    if (!control || !control->isObject())
        return;
    bool ok = false;
    const qint64 value = text.trimmed().toLongLong(&ok);
    if (!ok) {
        setStatus(QStringLiteral("max_length must be a number"));
        return;
    }
    const qint64 clamped = qBound<qint64>(qint64(1), value, qint64(1000));
    control->set(QStringLiteral("max_length"), Json::fromInt(clamped));
    emit selectedChanged();
    touch();
}

void Controller::setChoices(const QString &text)
{
    Json *tweak = selectedTweak();
    Json *control = (tweak && tweak->isObject()) ? tweak->find(QStringLiteral("control")) : nullptr;
    if (!control || !control->isObject())
        return;
    const Json type = control->value(QStringLiteral("type"));
    if (!type.isString() || type.toString() != QStringLiteral("choice"))
        return;

    Json choices = Json::fromArray();
    const QRegularExpression lineBreak(QStringLiteral("\\r\\n|\\n|\\r"));
    const QStringList lines = text.split(lineBreak);
    for (const QString &line : lines) {
        if (line.trimmed().isEmpty())
            continue;
        const int equals = line.indexOf(QLatin1Char('='));
        QString label = equals >= 0 ? line.left(equals) : line;
        QString raw = equals >= 0 ? line.mid(equals + 1) : QString();
        label = label.trimmed();
        if (label.isEmpty())
            continue;
        raw = raw.trimmed();
        Json value;
        if (!Json::parse(raw, value))
            value = Json::fromString(raw);
        Json choice = Json::fromObject();
        choice.set(QStringLiteral("label"), Json::fromString(label));
        choice.set(QStringLiteral("value"), value);
        choices.append(choice);
    }
    if (choices.size() == 0) {
        setStatus(QStringLiteral("A choice needs at least one row"));
        return;
    }
    control->set(QStringLiteral("choices"), choices);
    const qint64 current = toPythonInt(control->value(QStringLiteral("default"), Json::fromInt(0)),
                                       nullptr, 0);
    const qint64 next = std::min<qint64>(current, choices.size() - 1);
    control->set(QStringLiteral("default"), Json::fromInt(next));
    emit selectedChanged();
    touch();
}

void Controller::addWrite(const QString &kind, bool off)
{
    Json *writes = writeList(off);
    if (!writes)
        return;
    if (kind == QStringLiteral("plist")) {
        Json values = Json::fromObject();
        values.set(QStringLiteral("YourKey"), Json::fromBool(true));
        Json write = Json::fromObject();
        write.set(QStringLiteral("type"), Json::fromString(QStringLiteral("plist")));
        write.set(QStringLiteral("path"), Json::fromString(MANAGED_PATH));
        write.set(QStringLiteral("values"), values);
        writes->append(write);
    } else if (kind == QStringLiteral("file")) {
        Json write = Json::fromObject();
        write.set(QStringLiteral("type"), Json::fromString(QStringLiteral("file")));
        write.set(QStringLiteral("path"),
                  Json::fromString(QStringLiteral("/var/mobile/Library/Preferences/com.example.plist")));
        write.set(QStringLiteral("source"), Json::fromString(QString()));
        writes->append(write);
    } else if (kind == QStringLiteral("empty")) {
        Json write = Json::fromObject();
        write.set(QStringLiteral("type"), Json::fromString(QStringLiteral("empty")));
        write.set(QStringLiteral("path"),
                  Json::fromString(QStringLiteral("/var/mobile/Library/Preferences/com.example.plist")));
        writes->append(write);
    } else {
        return;
    }
    emit selectedChanged();
    touch(true);
}

void Controller::removeWrite(int index, bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
    if (!writes || !writes->isArray() || index < 0 || index >= writes->size())
        return;
    writes->removeAt(index);
    emit selectedChanged();
    touch(true);
}

void Controller::setWriteField(int index, const QString &field, const QString &value, bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
    if (!writes || !writes->isArray() || index < 0 || index >= writes->size())
        return;
    Json *write = &writes->array()[index];
    if (!write->isObject())
        return;
    if (field == QStringLiteral("type")
        && (value == QStringLiteral("plist") || value == QStringLiteral("file")
            || value == QStringLiteral("empty"))) {
        write->set(QStringLiteral("type"), Json::fromString(value));
        write->remove(QStringLiteral("values"));
        write->remove(QStringLiteral("source"));
        if (value == QStringLiteral("plist")) {
            Json values = Json::fromObject();
            values.set(QStringLiteral("YourKey"), Json::fromBool(true));
            write->set(QStringLiteral("values"), values);
        } else if (value == QStringLiteral("file")) {
            write->set(QStringLiteral("source"), Json::fromString(QString()));
        }
    } else if (field == QStringLiteral("path")) {
        write->set(QStringLiteral("path"), Json::fromString(value));
    } else if (field == QStringLiteral("source")) {
        write->set(QStringLiteral("source"), Json::fromString(value));
    } else if (field == QStringLiteral("owner")) {
        write->set(QStringLiteral("owner"),
                   Json::fromInt(value == QStringLiteral("0") ? 0 : 501));
    } else {
        return;
    }
    emit selectedChanged();
    touch(true);
}

void Controller::setWriteValue(int writeIndex, int keyIndex, const QString &key,
                               const QString &text, bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
    if (!writes || !writes->isArray() || writeIndex < 0 || writeIndex >= writes->size())
        return;
    Json *write = &writes->array()[writeIndex];
    if (!write->isObject())
        return;
    Json *values = write->find(QStringLiteral("values"));
    if (!values || !values->isObject())
        return;
    Json::Object items = values->object();
    if (keyIndex < 0 || keyIndex >= items.size())
        return;
    const QString cleaned = key.trimmed();
    if (cleaned.isEmpty())
        return;
    items[keyIndex].first = cleaned;
    items[keyIndex].second = parseValue(text);
    write->set(QStringLiteral("values"), objectFromItems(items));
    emit selectedChanged();
    touch(true);
}

void Controller::addWriteValue(int writeIndex, bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
    if (!writes || !writes->isArray() || writeIndex < 0 || writeIndex >= writes->size())
        return;
    Json *write = &writes->array()[writeIndex];
    if (!write->isObject())
        return;
    Json *values = write->find(QStringLiteral("values"));
    if (!values || !values->isObject()) {
        write->set(QStringLiteral("values"), Json::fromObject());
        values = write->find(QStringLiteral("values"));
    }
    QString key = QStringLiteral("NewKey");
    int number = 1;
    while (values->contains(key)) {
        ++number;
        key = QStringLiteral("NewKey%1").arg(number);
    }
    values->set(key, Json::fromBool(true));
    emit selectedChanged();
    touch(true);
}

void Controller::removeWriteValue(int writeIndex, int keyIndex, bool off)
{
    Json *tweak = selectedTweak();
    if (!tweak || !tweak->isObject())
        return;
    Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
    if (!writes || !writes->isArray() || writeIndex < 0 || writeIndex >= writes->size())
        return;
    Json *write = &writes->array()[writeIndex];
    if (!write->isObject())
        return;
    Json *values = write->find(QStringLiteral("values"));
    if (!values || !values->isObject())
        return;
    Json::Object items = values->object();
    if (keyIndex < 0 || keyIndex >= items.size())
        return;
    items.removeAt(keyIndex);
    write->set(QStringLiteral("values"), objectFromItems(items));
    emit selectedChanged();
    touch(true);
}

void Controller::attachFile(int writeIndex, const QVariant &url, bool off)
{
    const QString path = localPathFromUrl(url);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(QStringLiteral("Cannot read the file: %1").arg(file.errorString()));
        return;
    }
    const QByteArray data = file.readAll();
    file.close();
    if (data.size() > validation::MAX_SOURCE_BYTES) {
        setStatus(QStringLiteral("A template file must be 4 MB or smaller"));
        return;
    }
    const QString base = QFileInfo(path).fileName();
    QString stem = base;
    QString suffix;
    const int dot = base.lastIndexOf(QLatin1Char('.'));
    if (dot > 0) {
        stem = base.left(dot);
        suffix = base.mid(dot);
    }
    QString name = QStringLiteral("files/") + base;
    int number = 1;
    while (m_files.contains(name) && m_files.value(name) != data) {
        ++number;
        name = QStringLiteral("files/%1-%2%3").arg(stem).arg(number).arg(suffix);
    }
    m_files.insert(name, data);

    Json *tweak = selectedTweak();
    if (tweak && tweak->isObject()) {
        Json *writes = tweak->find(off ? QStringLiteral("writes_off") : QStringLiteral("writes"));
        if (writes && writes->isArray() && writeIndex >= 0 && writeIndex < writes->size()) {
            Json *write = &writes->array()[writeIndex];
            if (write->isObject())
                write->set(QStringLiteral("source"), Json::fromString(name));
        }
    }
    emit selectedChanged();
    touch(true);
    setStatus(QStringLiteral("Attached %1").arg(name));
}

void Controller::replaceMeta(const QString &title, const QString &author,
                             const QString &description, const QString &version)
{
    m_title = title;
    m_author = author;
    m_description = description;
    m_format = version.isEmpty() ? QStringLiteral("3") : version;
    emit metaChanged();
    touch();
}

void Controller::reset()
{
    m_config = Json::fromObject();
    m_tweaks.clear();
    m_files.clear();
    m_path.clear();
    m_hasPath = false;
    m_selected = -1;
    m_title = QStringLiteral("Untitled Template");
    m_author.clear();
    m_description.clear();
    m_format = QStringLiteral("3");
    m_dirty = false;
    refresh();
    emit metaChanged();
    emit tweaksChanged();
    emit selectedChanged();
    emit fileNameChanged();
    emit dirtyChanged();
    validate();
    m_goldenStatus.clear();
    m_goldenOk = false;
    emit goldenChanged();
}

void Controller::newTemplate()
{
    reset();
    setStatus(QStringLiteral("New template"));
}

void Controller::openUrl(const QVariant &url)
{
    const QString path = localPathFromUrl(url);
    Json config;
    QMap<QString, QByteArray> files;
    QString error;
    if (!archive::load(path, config, files, error)) {
        setStatus(error);
        return;
    }
    m_config = config;
    m_files = files;
    m_path = path;
    m_hasPath = true;
    m_tweaks.clear();
    const Json tweaks = config.value(QStringLiteral("tweaks"));
    if (tweaks.isArray()) {
        for (const Json &item : tweaks.array()) {
            if (item.isObject())
                m_tweaks.append(normalise(item));
        }
    }
    m_title = pyString(config.value(QStringLiteral("title"), Json::fromString(QString())));
    m_author = pyString(config.value(QStringLiteral("author"), Json::fromString(QString())));
    m_description =
        pyString(config.value(QStringLiteral("description"), Json::fromString(QString())));
    m_format = pyString(config.value(QStringLiteral("format_version"),
                                     Json::fromString(QStringLiteral("3"))));
    m_selected = m_tweaks.isEmpty() ? -1 : 0;
    m_dirty = false;
    refresh();
    emit metaChanged();
    emit tweaksChanged();
    emit selectedChanged();
    emit fileNameChanged();
    emit dirtyChanged();
    validate();
    m_goldenStatus.clear();
    m_goldenOk = false;
    emit goldenChanged();
    const int errors = errorCount();
    QString status = QStringLiteral("Opened %1 - %2 tweaks")
                         .arg(QFileInfo(path).fileName())
                         .arg(m_tweaks.size());
    if (errors > 0)
        status += QStringLiteral(", %1 errors").arg(errors);
    setStatus(status);
}

bool Controller::saveUrl(const QVariant &url)
{
    QString path = localPathFromUrl(url);
    if (!path.isEmpty() && !path.endsWith(QStringLiteral(".batter"), Qt::CaseInsensitive))
        path += QStringLiteral(".batter");
    validate();
    const int errors = errorCount();
    if (errors > 0) {
        setStatus(QStringLiteral("Fix %1 before saving").arg(plural(errors, QStringLiteral("error"))));
        return false;
    }
    QString error;
    if (!archive::save(path, configDict(), m_files, error)) {
        setStatus(error);
        return false;
    }
    m_path = path;
    m_hasPath = true;
    m_dirty = false;
    emit fileNameChanged();
    emit dirtyChanged();
    setStatus(QStringLiteral("Saved %1 - %2 tweaks").arg(fileName()).arg(m_tweaks.size()));
    verifyWithGoldenNugget();
    return true;
}

void Controller::verifyWithGoldenNugget()
{
    const QPair<bool, QString> result = golden::verify(configDict(), m_files);
    m_goldenOk = result.first;
    m_goldenStatus = result.second;
    emit goldenChanged();
    setStatus(result.second);
}

void Controller::validateNow()
{
    validate();
    const int errors = errorCount();
    const int warnings = warningCount();
    if (errors > 0) {
        setStatus(QStringLiteral("%1, %2")
                      .arg(plural(errors, QStringLiteral("error")),
                           plural(warnings, QStringLiteral("warning"))));
    } else {
        setStatus(QStringLiteral("Template is valid - %1")
                      .arg(plural(warnings, QStringLiteral("warning"))));
    }
}
