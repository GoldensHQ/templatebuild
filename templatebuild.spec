# -*- mode: python ; coding: utf-8 -*-
"""PyInstaller spec for TemplateBuild (used by the release workflow)."""
import sys

from PyInstaller.utils.hooks import collect_data_files

datas = [
    ("assets", "assets"),
    ("qml", "qml"),
]
# The QML files are loaded at runtime, so PyInstaller cannot discover the
# PySide6 modules they import on its own.
hiddenimports = [
    "PySide6.QtQml",
    "PySide6.QtQuick",
    "PySide6.QtQuickControls2",
    "PySide6.QtQuickDialogs2",
]
datas += collect_data_files("PySide6", includes=["qml/QtQuick/**", "qml/QtQml/**"])

a = Analysis(
    ["main.py"],
    pathex=[],
    binaries=[],
    datas=datas,
    hiddenimports=hiddenimports,
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name="TemplateBuild",
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=False,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch="universal2" if sys.platform == "darwin" else None,
    codesign_identity=None,
    entitlements_file=None,
)
coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=False,
    upx_exclude=[],
    name="TemplateBuild",
)

if sys.platform == "darwin":
    app = BUNDLE(
        coll,
        name="TemplateBuild.app",
        icon=None,
        bundle_identifier="com.goldenshq.templatebuild",
    )
