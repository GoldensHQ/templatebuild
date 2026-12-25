#pragma once

#include "json.h"

#include <QByteArray>
#include <QMap>
#include <QString>
#include <QVariantMap>
#include <QVector>
#include <optional>

namespace validation {

constexpr int MAX_TWEAKS = 64;
constexpr int MAX_WRITES = 32;
constexpr int MAX_SOURCE_BYTES = 4 * 1024 * 1024;
constexpr int RISK_LOW = 1;
constexpr int RISK_MEDIUM = 2;
constexpr int RISK_HIGH = 3;

struct Issue {
    QString severity;
    QString where;
    QString text;

    QVariantMap toVariant() const;
};

std::optional<QString> pathError(const Json &path);
int writeRisk(const Json &write);
int tweakRisk(const Json &tweak);
QString riskLabelForLevel(int level);
QString riskLabel(const Json &tweak);
QString pathSummary(const Json &tweak);
QVector<Issue> validateConfig(const Json &config,
                              const QMap<QString, QByteArray> &files);

} // namespace validation
