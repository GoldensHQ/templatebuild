#include "validation.h"

#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <algorithm>

namespace validation {

namespace {

const QString MANAGED_PREFIX = QStringLiteral("/var/Managed Preferences/");

const QStringList ALLOWED_PREFIXES = {
    QStringLiteral("/var/Managed Preferences/"),
    QStringLiteral("/var/mobile/"),
    QStringLiteral("/var/preferences/"),
    QStringLiteral("/var/db/"),
    QStringLiteral("/var/root/"),
    QStringLiteral("/var/MobileDevice/"),
    QStringLiteral("/var/containers/"),
};
const QStringList SYSTEM_PREFIXES = {
    QStringLiteral("/var/db/"),
    QStringLiteral("/var/root/"),
    QStringLiteral("/var/preferences/"),
    QStringLiteral("/var/MobileDevice/"),
    QStringLiteral("/var/containers/"),
};
const QStringList BLOCKED_PREFIXES = {
    QStringLiteral("/var/root/Library/Lockdown/"),
    QStringLiteral("/var/mobile/Library/Preferences/com.apple.purplebuddy.plist"),
    QStringLiteral("/var/Managed Preferences/mobile/com.apple.purplebuddy.plist"),
    QStringLiteral("/var/mobile/Library/Backup/"),
};

const QStringList WRITE_TYPES = {
    QStringLiteral("plist"), QStringLiteral("file"), QStringLiteral("empty")};
const QStringList CONTROL_TYPES = {
    QStringLiteral("slider"), QStringLiteral("text"), QStringLiteral("choice")};

const QRegularExpression ID_PATTERN(
    QStringLiteral("^[A-Za-z0-9][A-Za-z0-9_.-]{0,63}$"));
const QRegularExpression VERSION_PATTERN(
    QStringLiteral("^\\d{1,2}(\\.\\d{1,2}){0,2}$"));

Issue makeIssue(const QString &severity, const QString &where, const QString &text)
{
    return Issue{severity, where, text};
}

bool startsWithAny(const QString &text, const QStringList &prefixes)
{
    for (const QString &prefix : prefixes) {
        if (text.startsWith(prefix))
            return true;
    }
    return false;
}

QString posixNormpath(const QString &path)
{
    if (path.isEmpty())
        return QStringLiteral(".");
    int initialSlashes = 0;
    if (path.startsWith(QLatin1Char('/')))
        initialSlashes = 1;
    if (initialSlashes && path.startsWith(QStringLiteral("//"))
        && !path.startsWith(QStringLiteral("///"))) {
        initialSlashes = 2;
    }
    const QStringList comps = path.split(QLatin1Char('/'));
    QStringList newComps;
    for (const QString &comp : comps) {
        if (comp.isEmpty() || comp == QStringLiteral("."))
            continue;
        if (comp != QStringLiteral("..")
            || (initialSlashes == 0 && newComps.isEmpty())
            || (!newComps.isEmpty() && newComps.last() == QStringLiteral(".."))) {
            newComps.append(comp);
        } else if (!newComps.isEmpty()) {
            newComps.removeLast();
        }
    }
    QString result = newComps.join(QLatin1Char('/'));
    if (initialSlashes)
        result = QString(initialSlashes, QLatin1Char('/')) + result;
    return result.isEmpty() ? QStringLiteral(".") : result;
}

QString checkPlistValue(const Json &value, int depth = 0)
{
    if (depth > 16)
        return QStringLiteral("Plist values are nested too deeply.");
    if (value.isObject()) {
        for (const auto &item : value.object()) {
            const QString problem = checkPlistValue(item.second, depth + 1);
            if (!problem.isEmpty())
                return problem;
        }
    } else if (value.isArray()) {
        for (const Json &item : value.array()) {
            const QString problem = checkPlistValue(item, depth + 1);
            if (!problem.isEmpty())
                return problem;
        }
    } else if (value.isNull()) {
        return QStringLiteral("Plist values cannot be null.");
    }
    return {};
}

bool hasValueToken(const Json &value)
{
    if (value.isObject()) {
        for (const auto &item : value.object()) {
            if (hasValueToken(item.second))
                return true;
        }
        return false;
    }
    if (value.isArray()) {
        for (const Json &item : value.array()) {
            if (hasValueToken(item))
                return true;
        }
        return false;
    }
    return value.isString() && value.toString() == QStringLiteral("$value");
}

QVector<Json> writesOf(const Json &tweak, const QString &key)
{
    const Json *value = tweak.isObject() ? tweak.find(key) : nullptr;
    if (value && value->isArray())
        return value->array();
    return {};
}

QVector<Json> allWrites(const Json &tweak)
{
    QVector<Json> writes = writesOf(tweak, QStringLiteral("writes"));
    const QVector<Json> off = writesOf(tweak, QStringLiteral("writes_off"));
    writes += off;
    return writes;
}

void validateControl(const Json &tweak, const QString &where, QVector<Issue> &issues)
{
    const Json control = tweak.value(QStringLiteral("control"));
    if (!control.isObject()) {
        for (const Json &write : allWrites(tweak)) {
            if (write.isObject()
                && hasValueToken(write.value(QStringLiteral("values")))) {
                issues.append(makeIssue(
                    QStringLiteral("warning"), where,
                    QStringLiteral("'$value' is used but this tweak has no control.")));
            }
        }
        return;
    }

    const Json kindValue = control.value(QStringLiteral("type"));
    const QString kind = kindValue.isString() ? kindValue.toString() : QString();
    if (!CONTROL_TYPES.contains(kind)) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("Controls are slider, text or choice.")));
        return;
    }

    if (kind == QStringLiteral("slider")) {
        const QVector<QPair<QString, double>> fields = {
            {QStringLiteral("min"), 0.0},
            {QStringLiteral("max"), 1.0},
            {QStringLiteral("step"), 1.0},
        };
        QVector<double> numbers;
        for (const auto &field : fields) {
            const Json fallback = Json::fromInt(qint64(field.second));
            const Json value = control.value(field.first, fallback);
            if (!value.isNumber()) {
                issues.append(makeIssue(
                    QStringLiteral("error"), where,
                    QStringLiteral("Slider %1 must be a number.").arg(field.first)));
                return;
            }
            numbers.append(value.toDouble());
        }
        const double low = numbers[0];
        const double high = numbers[1];
        const double step = numbers[2];
        if (low >= high) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("A slider needs min below max.")));
        }
        if (step <= 0) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("A slider needs a positive step.")));
        }
        const Json defaultValue = control.value(QStringLiteral("default"), Json::fromDouble(low));
        if (!defaultValue.isNumber()) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("Slider default must be a number.")));
        }
    } else if (kind == QStringLiteral("text")) {
        const Json limit = control.value(QStringLiteral("max_length"), Json::fromInt(200));
        if (!limit.isInt() || limit.toInt() <= 0 || limit.toInt() > 1000) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("max_length must be between 1 and 1000.")));
        }
        const Json defaultValue = control.value(QStringLiteral("default"), Json::fromString(QString()));
        if (!defaultValue.isString()) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("A text default must be text.")));
        }
    } else {
        const Json choices = control.value(QStringLiteral("choices"));
        if (!choices.isArray() || choices.size() <= 0 || choices.size() > 50) {
            issues.append(makeIssue(
                QStringLiteral("error"), where,
                QStringLiteral("A choice needs between 1 and 50 choices.")));
            return;
        }
        for (const Json &choice : choices.array()) {
            if (!choice.isObject() || !choice.contains(QStringLiteral("value"))) {
                issues.append(makeIssue(
                    QStringLiteral("error"), where,
                    QStringLiteral("Each choice needs a label and a value.")));
                continue;
            }
            const Json label = choice.value(QStringLiteral("label"));
            if (!label.isString() || label.toString().trimmed().isEmpty()
                || label.toString().size() > 80) {
                issues.append(makeIssue(QStringLiteral("error"), where,
                                        QStringLiteral("Choice labels are short text.")));
            }
            const QString problem = checkPlistValue(choice.value(QStringLiteral("value")));
            if (!problem.isEmpty()) {
                issues.append(makeIssue(QStringLiteral("error"), where, problem));
            }
        }
        const Json index = control.value(QStringLiteral("default"), Json::fromInt(0));
        if (!index.isInt() || index.toInt() < 0 || index.toInt() >= choices.size()) {
            issues.append(makeIssue(
                QStringLiteral("error"), where,
                QStringLiteral("A choice default is the index of a choice.")));
        }
    }
}

void validateWrite(const Json &write, const QString &where,
                   const QMap<QString, QByteArray> &files, QVector<Issue> &issues)
{
    if (!write.isObject()) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("Each write must be an object.")));
        return;
    }
    const Json kindValue = write.value(QStringLiteral("type"));
    const QString kind = kindValue.isString() ? kindValue.toString() : QString();
    if (!WRITE_TYPES.contains(kind)) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("Writes are plist, file or empty.")));
        return;
    }

    const Json path = write.value(QStringLiteral("path"));
    if (const auto problem = pathError(path)) {
        issues.append(makeIssue(QStringLiteral("error"), where, *problem));
    }

    const Json owner = write.value(QStringLiteral("owner"), Json::fromInt(501));
    if (!owner.isNumber() || !(owner.toDouble() == 0.0 || owner.toDouble() == 501.0)) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("The owner is 501 (mobile) or 0 (root).")));
    }

    if (kind == QStringLiteral("plist")) {
        const Json values = write.value(QStringLiteral("values"));
        if (!values.isObject() || values.size() <= 0) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("A plist write needs at least one key.")));
            return;
        }
        const QString problem = checkPlistValue(values);
        if (!problem.isEmpty())
            issues.append(makeIssue(QStringLiteral("error"), where, problem));
    } else if (kind == QStringLiteral("file")) {
        const Json source = write.value(QStringLiteral("source"));
        const bool badSource = !source.isString() || source.toString().isEmpty()
            || posixNormpath(source.toString()) != source.toString()
            || source.toString().startsWith(QLatin1Char('/'))
            || source.toString().startsWith(QStringLiteral("../"))
            || source.toString() == QStringLiteral("..");
        if (badSource) {
            issues.append(makeIssue(
                QStringLiteral("error"), where,
                QStringLiteral("A file write needs a source inside the template.")));
        } else if (!files.contains(source.toString())) {
            issues.append(makeIssue(
                QStringLiteral("error"), where,
                QStringLiteral("Attach the file '%1' to the template.").arg(source.toString())));
        } else if (files.value(source.toString()).size() > MAX_SOURCE_BYTES) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("A template file must be 4 MB or smaller.")));
        }
    }
}

QString trimmedLabel(const Json &tweak)
{
    return tweak.value(QStringLiteral("label")).toString().trimmed();
}

QVector<int> versionParts(const QString &version)
{
    QVector<int> parts;
    for (const QString &piece : version.split(QLatin1Char('.')))
        parts.append(piece.toInt());
    return parts;
}

bool versionGreater(const QVector<int> &low, const QVector<int> &high)
{
    const int count = qMin(low.size(), high.size());
    for (int i = 0; i < count; ++i) {
        if (low[i] != high[i])
            return low[i] > high[i];
    }
    return low.size() > high.size();
}

void validateTweak(const Json &tweak, int index, const QMap<QString, QByteArray> &files,
                   QSet<QString> &seenIds, QVector<Issue> &issues)
{
    if (!tweak.isObject()) {
        issues.append(makeIssue(QStringLiteral("error"),
                                QStringLiteral("Tweak %1").arg(index + 1),
                                QStringLiteral("Each tweak must be an object.")));
        return;
    }

    const Json rawLabel = tweak.value(QStringLiteral("label"));
    QString where = QStringLiteral("Tweak %1").arg(index + 1);
    if (rawLabel.isString() && !rawLabel.toString().trimmed().isEmpty()) {
        where = QStringLiteral("Tweak %1 - %2")
                    .arg(index + 1)
                    .arg(rawLabel.toString().trimmed().left(28));
    }

    const Json idValue = tweak.value(QStringLiteral("id"));
    if (!idValue.isString() || !ID_PATTERN.match(idValue.toString()).hasMatch()) {
        issues.append(makeIssue(
            QStringLiteral("error"), where,
            QStringLiteral("Each tweak needs an id of letters, digits, '.', '_' or '-'.")));
    } else if (seenIds.contains(idValue.toString())) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("The id '%1' is used twice.")
                                    .arg(idValue.toString())));
    } else {
        seenIds.insert(idValue.toString());
    }

    if (!rawLabel.isString() || rawLabel.toString().trimmed().isEmpty()
        || rawLabel.toString().size() > 80) {
        issues.append(makeIssue(
            QStringLiteral("error"), where,
            QStringLiteral("Every tweak needs a label of at most 80 characters.")));
    }

    const Json description =
        tweak.value(QStringLiteral("description"), Json::fromString(QString()));
    if (!description.isString() || description.toString().size() > 500) {
        issues.append(makeIssue(
            QStringLiteral("error"), where,
            QStringLiteral("The description may have at most 500 characters.")));
    }

    const Json defaultValue = tweak.value(QStringLiteral("default"), Json::fromBool(false));
    if (!defaultValue.isBool()) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("Default must be true or false.")));
    }

    for (const QString &key : {QStringLiteral("min_version"), QStringLiteral("max_version")}) {
        const Json value = tweak.value(key, Json::fromString(QString()));
        if (!value.isString()
            || (!value.toString().isEmpty()
                && !VERSION_PATTERN.match(value.toString()).hasMatch())) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("iOS versions look like 18 or 18.4.")));
        }
    }

    const Json lowValue = tweak.value(QStringLiteral("min_version"), Json::fromString(QString()));
    const Json highValue = tweak.value(QStringLiteral("max_version"), Json::fromString(QString()));
    if (lowValue.isString() && highValue.isString() && !lowValue.toString().isEmpty()
        && !highValue.toString().isEmpty()
        && VERSION_PATTERN.match(lowValue.toString()).hasMatch()
        && VERSION_PATTERN.match(highValue.toString()).hasMatch()) {
        if (versionGreater(versionParts(lowValue.toString()), versionParts(highValue.toString()))) {
            issues.append(makeIssue(QStringLiteral("error"), where,
                                    QStringLiteral("min_version is above max_version.")));
        }
    }

    validateControl(tweak, where, issues);

    const Json writes = tweak.value(QStringLiteral("writes"));
    const Json writesOff = tweak.value(QStringLiteral("writes_off"), Json::fromArray());
    if (!writes.isArray() || writes.size() <= 0 || !writesOff.isArray()) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("A tweak needs between 1 and 32 writes.")));
        return;
    }
    if (writes.size() + writesOff.size() > MAX_WRITES) {
        issues.append(makeIssue(QStringLiteral("error"), where,
                                QStringLiteral("A tweak may have at most 32 writes.")));
    }
    for (const Json &write : writes.array())
        validateWrite(write, where, files, issues);
    for (const Json &write : writesOff.array())
        validateWrite(write, where, files, issues);
}

} // namespace

QVariantMap Issue::toVariant() const
{
    return {{QStringLiteral("severity"), severity},
            {QStringLiteral("where"), where},
            {QStringLiteral("text"), text}};
}

std::optional<QString> pathError(const Json &path)
{
    if (!path.isString() || !path.toString().startsWith(QStringLiteral("/var/")))
        return QStringLiteral("Paths must be absolute and start with /var/.");
    const QString value = path.toString();
    if (posixNormpath(value) != value || value.contains(QChar(0))
        || value.endsWith(QLatin1Char('/'))) {
        return QStringLiteral("Paths may not contain '..', '//' or a trailing slash.");
    }
    if (!startsWithAny(value, ALLOWED_PREFIXES))
        return QStringLiteral("GoldenNugget cannot write to this location.");
    if (startsWithAny(value, BLOCKED_PREFIXES))
        return QStringLiteral("This file is protected and cannot be changed by a template.");
    return std::nullopt;
}

int writeRisk(const Json &write)
{
    if (!write.isObject())
        return RISK_MEDIUM;
    const Json pathValue = write.value(QStringLiteral("path"), Json::fromString(QString()));
    const QString path = pathValue.isString() ? pathValue.toString() : QString();
    if (startsWithAny(path, SYSTEM_PREFIXES))
        return RISK_HIGH;
    const Json typeValue = write.value(QStringLiteral("type"));
    if (!typeValue.isString() || typeValue.toString() != QStringLiteral("plist")
        || !path.startsWith(MANAGED_PREFIX)) {
        return RISK_MEDIUM;
    }
    return RISK_LOW;
}

int tweakRisk(const Json &tweak)
{
    int risk = RISK_LOW;
    for (const Json &write : allWrites(tweak))
        risk = qMax(risk, writeRisk(write));
    return risk;
}

QString riskLabelForLevel(int level)
{
    switch (level) {
    case RISK_LOW: return QStringLiteral("Low");
    case RISK_MEDIUM: return QStringLiteral("Medium");
    case RISK_HIGH: return QStringLiteral("High");
    default: return QStringLiteral("Low");
    }
}

QString riskLabel(const Json &tweak)
{
    return riskLabelForLevel(tweakRisk(tweak));
}

QString pathSummary(const Json &tweak)
{
    QStringList paths;
    for (const Json &write : allWrites(tweak)) {
        if (!write.isObject())
            continue;
        const Json pathValue = write.value(QStringLiteral("path"));
        if (!pathValue.isString())
            continue;
        const QString path = pathValue.toString();
        if (!paths.contains(path))
            paths.append(path);
    }
    if (paths.isEmpty())
        return QStringLiteral("No writes yet");
    QString first = paths.first();
    first.replace(QStringLiteral("/var/Managed Preferences/mobile/"), QString());
    if (paths.size() > 1)
        return QStringLiteral("%1  +%2").arg(first).arg(paths.size() - 1);
    return first;
}

QVector<Issue> validateConfig(const Json &config,
                              const QMap<QString, QByteArray> &files)
{
    QVector<Issue> issues;
    if (!config.isObject()) {
        return {makeIssue(QStringLiteral("error"), QStringLiteral("Header"),
                          QStringLiteral("config.json must be an object."))};
    }

    const Json title = config.value(QStringLiteral("title"));
    if (!title.isString() || title.toString().trimmed().isEmpty()) {
        issues.append(makeIssue(QStringLiteral("error"), QStringLiteral("Header"),
                                QStringLiteral("The template needs a title.")));
    }
    const Json author = config.value(QStringLiteral("author"));
    if (!author.isString() || author.toString().trimmed().isEmpty()) {
        issues.append(makeIssue(QStringLiteral("error"), QStringLiteral("Header"),
                                QStringLiteral("The template needs an author name.")));
    }
    const Json description =
        config.value(QStringLiteral("description"), Json::fromString(QString()));
    if (!description.isString()) {
        issues.append(makeIssue(QStringLiteral("error"), QStringLiteral("Header"),
                                QStringLiteral("The description must be text.")));
    }
    const QString version = pyString(
        config.value(QStringLiteral("format_version"), Json::fromString(QString())));
    if (version != QStringLiteral("3")) {
        issues.append(makeIssue(
            QStringLiteral("warning"), QStringLiteral("Header"),
            QStringLiteral("TemplateBuild edits format 3 templates; this one says format %1.")
                .arg(version.isEmpty() ? QStringLiteral("none") : version)));
    }
    const Json tweaks = config.value(QStringLiteral("tweaks"));
    if (!tweaks.isArray()) {
        issues.append(makeIssue(QStringLiteral("error"), QStringLiteral("Header"),
                                QStringLiteral("A format 3 template needs a tweaks list.")));
        return issues;
    }
    if (tweaks.size() > MAX_TWEAKS) {
        issues.append(makeIssue(QStringLiteral("error"), QStringLiteral("Tweaks"),
                                QStringLiteral("A template may have at most 64 tweaks.")));
    }
    if (tweaks.size() == 0) {
        issues.append(makeIssue(
            QStringLiteral("warning"), QStringLiteral("Tweaks"),
            QStringLiteral("Add a tweak to give the template a switch.")));
    }

    QSet<QString> seenIds;
    QHash<QString, Json> wholeFiles;
    QSet<QString> plistPaths;
    for (int index = 0; index < tweaks.size(); ++index) {
        const Json &tweak = tweaks.array()[index];
        validateTweak(tweak, index, files, seenIds, issues);
        if (!tweak.isObject())
            continue;
        for (const Json &write : allWrites(tweak)) {
            if (!write.isObject())
                continue;
            const Json kindValue = write.value(QStringLiteral("type"));
            const Json pathValue = write.value(QStringLiteral("path"));
            if (!pathValue.isString())
                continue;
            const QString path = pathValue.toString();
            const QString kind = kindValue.isString() ? kindValue.toString() : QString();
            const QString where = QStringLiteral("Tweak %1").arg(index + 1);
            if (kind == QStringLiteral("plist")) {
                if (wholeFiles.contains(path)) {
                    issues.append(makeIssue(
                        QStringLiteral("error"), where,
                        QStringLiteral("Another tweak replaces %1 as a whole file.").arg(path)));
                }
                plistPaths.insert(path);
            } else if (kind == QStringLiteral("file") || kind == QStringLiteral("empty")) {
                const Json source = kind == QStringLiteral("file")
                    ? write.value(QStringLiteral("source"), Json::fromString(QString()))
                    : Json::fromString(QString());
                if (plistPaths.contains(path)) {
                    issues.append(makeIssue(
                        QStringLiteral("error"), where,
                        QStringLiteral("Another tweak writes plist keys to %1.").arg(path)));
                }
                if (wholeFiles.contains(path) && wholeFiles.value(path) != source) {
                    issues.append(makeIssue(
                        QStringLiteral("error"), where,
                        QStringLiteral("Another tweak replaces %1 with different contents.")
                            .arg(path)));
                }
                wholeFiles.insert(path, source);
            }
        }
    }
    return issues;
}

} // namespace validation
