#pragma once

#include "json.h"

#include <QByteArray>
#include <QMap>
#include <QString>

namespace archive {

// Returns (config, files).  files are the archive's other entries, relative
// to config.json.
bool load(const QString &path, Json &config, QMap<QString, QByteArray> &files,
          QString &error);

bool save(const QString &path, const Json &config,
          const QMap<QString, QByteArray> &files, QString &error);

} // namespace archive
