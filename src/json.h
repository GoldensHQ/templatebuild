#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>
#include <utility>

// A small ordered JSON value.  Python's json module preserves object key order
// and distinguishes integers from floats; Qt's QJsonObject/QJsonValue does
// neither, so the template code keeps its own parser and serializer.
class Json {
public:
    enum class Type { Null, Bool, Int, Double, String, Array, Object };
    using Array = QVector<Json>;
    using Object = QVector<QPair<QString, Json>>;

    Json();

    static Json null();
    static Json fromBool(bool value);
    static Json fromInt(qint64 value);
    static Json fromDouble(double value);
    static Json fromString(const QString &value);
    static Json fromArray(const Array &value = {});
    static Json fromObject(const Object &value = {});

    Type type() const { return m_type; }
    bool isNull() const { return m_type == Type::Null; }
    bool isBool() const { return m_type == Type::Bool; }
    bool isInt() const { return m_type == Type::Int; }
    bool isDouble() const { return m_type == Type::Double; }
    bool isNumber() const { return m_type == Type::Int || m_type == Type::Double; }
    bool isString() const { return m_type == Type::String; }
    bool isArray() const { return m_type == Type::Array; }
    bool isObject() const { return m_type == Type::Object; }

    bool toBool() const { return m_bool; }
    qint64 toInt() const { return m_int; }
    double toDouble() const;
    const QString &toString() const { return m_string; }

    Array &array() { return m_array; }
    const Array &array() const { return m_array; }
    Object &object() { return m_object; }
    const Object &object() const { return m_object; }

    int size() const;
    bool isEmpty() const;
    bool truthy() const;

    Json *find(const QString &key);
    const Json *find(const QString &key) const;
    bool contains(const QString &key) const;
    Json value(const QString &key, const Json &fallback = Json()) const;
    void set(const QString &key, const Json &value);
    bool remove(const QString &key);

    void append(const Json &value);
    void removeAt(int index);

    bool operator==(const Json &other) const;
    bool operator!=(const Json &other) const { return !(*this == other); }

    static bool parse(const QByteArray &data, Json &out, QString *error = nullptr);
    static bool parse(const QString &text, Json &out, QString *error = nullptr);

    // indent < 0 matches Python's compact json.dumps(value) spacing;
    // indent >= 0 matches json.dumps(value, indent=indent).
    QString dump(int indent = -1) const;

private:
    Type m_type = Type::Null;
    bool m_bool = false;
    qint64 m_int = 0;
    double m_double = 0.0;
    QString m_string;
    Array m_array;
    Object m_object;

    void write(QString &out, int indent, int level) const;
};

// Python-like helpers used by the controller and validator.
QString pyString(const Json &value);
QString jsonCompact(const Json &value);
QString formatG(double value);
