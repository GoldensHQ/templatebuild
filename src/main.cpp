#include "controller.h"

#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>

int main(int argc, char *argv[])
{
    QQuickStyle::setStyle(QStringLiteral("Basic"));
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("TemplateBuild"));
    app.setApplicationDisplayName(QStringLiteral("TemplateBuild"));
    app.setDesktopFileName(QStringLiteral("templatebuild"));
    app.setOrganizationName(QStringLiteral("GoldenNugget"));
    app.setWindowIcon(QIcon(QStringLiteral(":/assets/icon.svg")));

    QFont font(QStringLiteral("Inter Variable"), 10);
    const QString fontPath = QStringLiteral(":/assets/InterVariable.ttf");
    if (QFileInfo::exists(fontPath)) {
        const int fontId = QFontDatabase::addApplicationFont(fontPath);
        if (fontId >= 0) {
            const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
            if (!families.isEmpty())
                font.setFamily(families.first());
        }
    }
    app.setFont(font);

    Controller controller;
    int result = 0;
    {
        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty(QStringLiteral("controller"), &controller);
        engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
        if (engine.rootObjects().isEmpty())
            return 1;
        result = app.exec();
    }
    return result;
}
