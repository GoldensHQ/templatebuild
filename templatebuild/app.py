"""Application entry: one QML engine, one controller, the shared Inter font."""
from __future__ import annotations

import sys
from pathlib import Path

from PySide6.QtCore import QUrl
from PySide6.QtGui import QFont, QFontDatabase, QGuiApplication, QIcon
from PySide6.QtQml import QQmlApplicationEngine
from PySide6.QtQuickControls2 import QQuickStyle

from .controller import Controller

ROOT = Path(__file__).resolve().parents[1]


def _load_font(app: QGuiApplication) -> None:
    font_path = ROOT / "assets" / "InterVariable.ttf"
    family = "Inter Variable"
    if font_path.is_file():
        font_id = QFontDatabase.addApplicationFont(str(font_path))
        families = QFontDatabase.applicationFontFamilies(font_id) if font_id >= 0 else []
        if families:
            family = families[0]
    app.setFont(QFont(family, 10))


def main() -> int:
    QQuickStyle.setStyle("Basic")
    app = QGuiApplication(sys.argv)
    app.setApplicationName("TemplateBuild")
    app.setApplicationDisplayName("TemplateBuild")
    app.setDesktopFileName("templatebuild")
    app.setOrganizationName("GoldenNugget")
    app.setWindowIcon(QIcon(str(ROOT / "assets" / "icon.svg")))
    _load_font(app)

    controller = Controller()
    engine = QQmlApplicationEngine()
    engine.rootContext().setContextProperty("controller", controller)
    engine.load(QUrl.fromLocalFile(str(ROOT / "qml" / "Main.qml")))
    if not engine.rootObjects():
        return 1
    result = app.exec()
    # Destroy the QML tree while the controller still exists, so no binding
    # reads a null context property during shutdown.
    del engine
    return result


if __name__ == "__main__":
    raise SystemExit(main())
