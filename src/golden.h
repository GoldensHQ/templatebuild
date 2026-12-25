#pragma once

#include "json.h"

#include <QByteArray>
#include <QMap>
#include <QPair>
#include <QString>

namespace golden {

QString findGolden();
bool available();

// Run GoldenNugget's own Python loader against a template.
QPair<bool, QString> verify(const Json &config,
                            const QMap<QString, QByteArray> &files);

} // namespace golden
