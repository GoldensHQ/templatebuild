#include "archive.h"

#include "miniz.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

namespace {

QString zipError(mz_zip_archive *zip, const QString &fallback)
{
    if (!zip)
        return fallback;
    const char *message = mz_zip_get_error_string(mz_zip_get_last_error(zip));
    if (!message || !*message)
        return fallback;
    const QString text = QString::fromUtf8(message);
    return text.isEmpty() ? fallback : text;
}

QByteArray extractEntry(mz_zip_archive *zip, mz_uint index, bool *ok)
{
    size_t size = 0;
    void *buffer = mz_zip_reader_extract_to_heap(zip, index, &size, 0);
    if (!buffer) {
        *ok = false;
        return {};
    }
    QByteArray bytes(static_cast<const char *>(buffer), int(size));
    mz_free(buffer);
    *ok = true;
    return bytes;
}

} // namespace

namespace archive {

bool load(const QString &path, Json &config, QMap<QString, QByteArray> &files,
          QString &error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot open the template: %1").arg(file.errorString());
        return false;
    }
    const QByteArray data = file.readAll();
    file.close();

    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    if (!mz_zip_reader_init_mem(&zip, data.constData(), size_t(data.size()), 0)) {
        error = QStringLiteral("Cannot open the template: %1")
                    .arg(zipError(&zip, QStringLiteral("not a valid zip archive")));
        return false;
    }

    struct Guard {
        mz_zip_archive *zip;
        ~Guard() { mz_zip_reader_end(zip); }
    } guard{&zip};

    struct Entry {
        QString name;
        mz_uint index;
    };
    QVector<Entry> entries;
    const mz_uint count = mz_zip_reader_get_num_files(&zip);
    for (mz_uint i = 0; i < count; ++i) {
        const mz_uint length = mz_zip_reader_get_filename(&zip, i, nullptr, 0);
        if (length == 0)
            continue;
        QByteArray raw(int(length), Qt::Uninitialized);
        mz_zip_reader_get_filename(&zip, i, raw.data(), length);
        if (raw.endsWith('\0'))
            raw.chop(1);
        const QString name = QString::fromUtf8(raw);
        if (name.endsWith(QLatin1Char('/')))
            continue;
        entries.append({name, i});
    }

    int configIndex = -1;
    for (int i = 0; i < entries.size(); ++i) {
        if (!entries[i].name.toLower().endsWith(QStringLiteral("config.json")))
            continue;
        if (configIndex < 0
            || entries[i].name.size() < entries[configIndex].name.size()) {
            configIndex = i;
        }
    }
    if (configIndex < 0) {
        error = QStringLiteral("The archive has no config.json.");
        return false;
    }

    const QString configName = entries[configIndex].name;
    const QString base = configName.left(configName.size() - int(qstrlen("config.json")));
    bool ok = false;
    const QByteArray rawConfig = extractEntry(&zip, entries[configIndex].index, &ok);
    if (!ok) {
        error = QStringLiteral("Cannot open the template: %1")
                    .arg(zipError(&zip, QStringLiteral("cannot read config.json")));
        return false;
    }

    QString parseError;
    if (!Json::parse(rawConfig, config, &parseError)) {
        error = QStringLiteral("config.json is not valid JSON: %1").arg(parseError);
        return false;
    }
    if (!config.isObject()) {
        error = QStringLiteral("config.json must be an object.");
        return false;
    }

    files.clear();
    for (int i = 0; i < entries.size(); ++i) {
        if (i == configIndex)
            continue;
        const QString name = entries[i].name;
        QString relative = name;
        if (!base.isEmpty() && name.startsWith(base))
            relative = name.mid(base.size());
        bool entryOk = false;
        const QByteArray bytes = extractEntry(&zip, entries[i].index, &entryOk);
        if (!entryOk) {
            error = QStringLiteral("Cannot open the template: %1")
                        .arg(zipError(&zip, QStringLiteral("cannot read an archive entry")));
            return false;
        }
        files.insert(relative, bytes);
    }
    return true;
}

bool save(const QString &path, const Json &config,
          const QMap<QString, QByteArray> &files, QString &error)
{
    const QString absolute = QFileInfo(path).absoluteFilePath();
    const QString directory = QFileInfo(absolute).absolutePath();
    if (!QDir().mkpath(directory)) {
        error = QStringLiteral("Cannot save the template: cannot create %1").arg(directory);
        return false;
    }

    mz_zip_archive zip;
    mz_zip_zero_struct(&zip);
    if (!mz_zip_writer_init_heap(&zip, 0, 0)) {
        error = QStringLiteral("Cannot save the template: %1")
                    .arg(zipError(&zip, QStringLiteral("cannot create the archive")));
        return false;
    }

    bool ok = true;
    const QByteArray payload = (config.dump(2) + QLatin1Char('\n')).toUtf8();
    if (!mz_zip_writer_add_mem(&zip, "config.json", payload.constData(),
                               size_t(payload.size()), MZ_DEFAULT_COMPRESSION)) {
        ok = false;
    }
    if (ok) {
        for (auto it = files.constBegin(); it != files.constEnd(); ++it) {
            if (it.key().toLower().endsWith(QStringLiteral("config.json")))
                continue;
            const QByteArray name = it.key().toUtf8();
            if (!mz_zip_writer_add_mem(&zip, name.constData(), it.value().constData(),
                                       size_t(it.value().size()), MZ_DEFAULT_COMPRESSION)) {
                ok = false;
                break;
            }
        }
    }

    void *buffer = nullptr;
    size_t bufferSize = 0;
    if (ok) {
        if (!mz_zip_writer_finalize_heap_archive(&zip, &buffer, &bufferSize)) {
            ok = false;
            error = QStringLiteral("Cannot save the template: %1")
                        .arg(zipError(&zip, QStringLiteral("cannot finish the archive")));
        }
    } else if (error.isEmpty()) {
        error = QStringLiteral("Cannot save the template: %1")
                    .arg(zipError(&zip, QStringLiteral("cannot add an archive entry")));
    }
    mz_zip_writer_end(&zip);

    if (!ok) {
        if (buffer)
            mz_free(buffer);
        if (error.isEmpty())
            error = QStringLiteral("Cannot save the template.");
        return false;
    }

    QSaveFile output(path);
    bool written = output.open(QIODevice::WriteOnly);
    if (written) {
        const qint64 size = qint64(bufferSize);
        written = output.write(static_cast<const char *>(buffer), size) == size;
        if (!written)
            error = QStringLiteral("Cannot save the template: %1").arg(output.errorString());
    } else {
        error = QStringLiteral("Cannot save the template: %1").arg(output.errorString());
    }
    mz_free(buffer);

    if (!written) {
        output.cancelWriting();
        if (error.isEmpty())
            error = QStringLiteral("Cannot save the template.");
        return false;
    }
    if (!output.commit()) {
        error = QStringLiteral("Cannot save the template: %1").arg(output.errorString());
        return false;
    }
    return true;
}

} // namespace archive
