#include "golden.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

namespace golden {

QString findGolden()
{
    QStringList candidates;
    const QString environment = qEnvironmentVariable("GOLDENNUGGET_DIR");
    if (!environment.isEmpty())
        candidates.append(environment);

    const QDir appDir(QCoreApplication::applicationDirPath());
    candidates.append(appDir.absoluteFilePath(QStringLiteral("../GoldenNugget")));
    candidates.append(appDir.absoluteFilePath(QStringLiteral("../../GoldenNugget")));
    candidates.append(appDir.absoluteFilePath(QStringLiteral("../../../GoldenNugget")));

    for (const QString &candidate : candidates) {
        if (candidate.isEmpty())
            continue;
        const QString clean = QDir::cleanPath(candidate);
        const QFileInfo loader(
            QDir(clean).filePath(QStringLiteral("src/tweaks/posterboard/community_tweaks.py")));
        if (loader.isFile())
            return clean;
    }
    return QString();
}

bool available()
{
    return !findGolden().isEmpty();
}

namespace {

const char *CHECK_SCRIPT =
    "import sys, json, base64\n"
    "def emit(ok, message):\n"
    "    sys.stdout.write('__TB_RESULT__' + json.dumps({'ok': bool(ok), 'message': str(message)}) + '\\n')\n"
    "    sys.stdout.flush()\n"
    "try:\n"
    "    data = json.loads(sys.stdin.buffer.read().decode('utf-8'))\n"
    "except Exception as error:\n"
    "    emit(False, \"GoldenNugget's loader could not be imported: \" + str(error))\n"
    "    raise SystemExit(0)\n"
    "sys.path.insert(0, data.get('repo', ''))\n"
    "try:\n"
    "    from src.tweaks.posterboard.community_tweaks import parse_tweaks\n"
    "except Exception as error:\n"
    "    emit(False, \"GoldenNugget's loader could not be imported: \" + str(error))\n"
    "    raise SystemExit(0)\n"
    "files = {}\n"
    "for name, encoded in (data.get('files') or {}).items():\n"
    "    files[name] = base64.b64decode(encoded)\n"
    "def read_source(relative):\n"
    "    if relative not in files:\n"
    "        raise ValueError(\"The template does not contain '%s'.\" % relative)\n"
    "    return files[relative]\n"
    "tweaks = (data.get('config') or {}).get('tweaks')\n"
    "if not isinstance(tweaks, list):\n"
    "    tweaks = []\n"
    "try:\n"
    "    parsed = parse_tweaks(tweaks, read_source)\n"
    "except Exception as error:\n"
    "    emit(False, str(error))\n"
    "    raise SystemExit(0)\n"
    "emit(True, 'GoldenNugget accepted all %d tweaks.' % len(parsed))\n";

} // namespace

QPair<bool, QString> verify(const Json &config,
                            const QMap<QString, QByteArray> &files)
{
    const QString repo = findGolden();
    if (repo.isEmpty()) {
        return {false,
                QStringLiteral("GoldenNugget was not found next to this app (set GOLDENNUGGET_DIR).")};
    }

    QString program = QStandardPaths::findExecutable(QStringLiteral("python3"));
    if (program.isEmpty())
        program = QStandardPaths::findExecutable(QStringLiteral("python"));
    if (program.isEmpty())
        program = QStandardPaths::findExecutable(QStringLiteral("py"));
    if (program.isEmpty()) {
        return {false,
                QStringLiteral("GoldenNugget's loader could not be imported: Python 3 was not found.")};
    }

    Json fileMap = Json::fromObject();
    for (auto it = files.constBegin(); it != files.constEnd(); ++it) {
        fileMap.set(it.key(), Json::fromString(QString::fromLatin1(it.value().toBase64())));
    }
    Json envelope = Json::fromObject();
    envelope.set(QStringLiteral("repo"), Json::fromString(repo));
    envelope.set(QStringLiteral("config"), config);
    envelope.set(QStringLiteral("files"), fileMap);
    const QByteArray input = envelope.dump(-1).toUtf8();

    QStringList arguments;
    if (QFileInfo(program).fileName().startsWith(QStringLiteral("py"), Qt::CaseInsensitive)
        && QFileInfo(program).suffix().isEmpty()) {
        arguments << QStringLiteral("-3");
    }
    arguments << QStringLiteral("-c") << QString::fromUtf8(CHECK_SCRIPT);

    QProcess process;
    process.setProcessChannelMode(QProcess::SeparateChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        return {false,
                QStringLiteral("GoldenNugget's loader could not be imported: %1")
                    .arg(process.errorString())};
    }
    process.write(input);
    process.closeWriteChannel();
    if (!process.waitForFinished(20000)) {
        process.kill();
        process.waitForFinished(2000);
        return {false,
                QStringLiteral("GoldenNugget's loader could not be imported: the check timed out.")};
    }

    const QString output = QString::fromUtf8(process.readAllStandardOutput());
    const QStringList lines = output.split(QLatin1Char('\n'));
    const QString marker = QStringLiteral("__TB_RESULT__");
    for (const QString &line : lines) {
        if (!line.startsWith(marker))
            continue;
        Json result;
        if (Json::parse(line.mid(marker.size()), result) && result.isObject()) {
            const Json ok = result.value(QStringLiteral("ok"));
            const Json message = result.value(QStringLiteral("message"));
            return {ok.isBool() && ok.toBool(), pyString(message)};
        }
    }

    QString detail = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (detail.isEmpty())
        detail = process.errorString();
    return {false,
            QStringLiteral("GoldenNugget's loader could not be imported: %1").arg(detail)};
}

} // namespace golden
