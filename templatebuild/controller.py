"""The QML-facing controller: template state, editing and file I/O."""
from __future__ import annotations

import json
import os
import re
from pathlib import Path

from PySide6.QtCore import Property, QObject, QUrl, Signal, Slot

from . import archive, golden
from .models import TweakListModel
from .validation import RISK_LABELS, path_summary, risk_label, tweak_risk, validate_config, write_risk

MANAGED = "/var/Managed Preferences/mobile/com.apple.springboard.plist"
KINDS = ("switch", "slider", "text", "choice")


def _slug(text: str) -> str:
    slug = re.sub(r"[^a-z0-9_.-]+", "-", text.lower()).strip("-")
    return slug[:40] or "tweak"


def _control_summary(tweak: dict) -> str:
    """The default value GoldenNugget shows next to a tweak's control."""
    control = tweak.get("control")
    if not isinstance(control, dict):
        return ""
    kind = control.get("type")
    if kind == "slider":
        value = control.get("default", control.get("min", 0))
        try:
            return f"{float(value):g}"
        except (TypeError, ValueError):
            return str(value)
    if kind == "text":
        value = control.get("default", "")
        return str(value) if value else "Empty"
    if kind == "choice":
        choices = control.get("choices")
        index = control.get("default", 0)
        if isinstance(choices, list) and isinstance(index, int) and 0 <= index < len(choices):
            choice = choices[index]
            if isinstance(choice, dict):
                return str(choice.get("label") or choice.get("value") or "")
    return ""


class Controller(QObject):
    metaChanged = Signal()
    tweaksChanged = Signal()
    selectedChanged = Signal()
    issuesChanged = Signal()
    dirtyChanged = Signal()
    fileNameChanged = Signal()
    statusChanged = Signal()
    goldenChanged = Signal()

    def __init__(self, parent=None):
        super().__init__(parent)
        self._model = TweakListModel(self)
        self._files: dict[str, bytes] = {}
        self._path: str | None = None
        self._dirty = False
        self._selected = -1
        self._issues: list[dict] = []
        self._status = "Ready"
        self._golden_status = ""
        self._golden_ok = False
        self._config: dict = {}
        self._meta = {"title": "Untitled Template", "author": "", "description": ""}
        self._tweaks: list[dict] = []
        self._format = "3"
        self._golden_available = golden.find_golden() is not None
        self._refresh()
        self._validate()

    # ------------------------------------------------------------------ model
    def _refresh(self) -> None:
        rows = []
        for tweak in self._tweaks:
            control = tweak.get("control") if isinstance(tweak.get("control"), dict) else {}
            rows.append({
                "id": tweak.get("id", ""),
                "label": tweak.get("label", "Untitled tweak"),
                "description": tweak.get("description", ""),
                "kind": control.get("type", "switch"),
                "defaultOn": bool(tweak.get("default", False)),
                "pathSummary": path_summary(tweak),
                "risk": risk_label(tweak),
                "riskLevel": tweak_risk(tweak),
                "minVersion": tweak.get("min_version", ""),
                "maxVersion": tweak.get("max_version", ""),
                "controlSummary": _control_summary(tweak),
            })
        self._model.reset(rows)

    def _config_dict(self) -> dict:
        config = dict(self._config)
        config["title"] = self._meta["title"]
        config["author"] = self._meta["author"]
        config["description"] = self._meta["description"]
        config["format_version"] = self._format
        config["tweaks"] = self._tweaks
        return config

    def _validate(self) -> None:
        self._issues = validate_config(self._config_dict(), self._files)
        self.issuesChanged.emit()

    def _touch(self, *, model: bool = False, selected: bool = False) -> None:
        self._dirty = True
        self.dirtyChanged.emit()
        if model:
            self._refresh()
            self.tweaksChanged.emit()
        if selected:
            self.selectedChanged.emit()
        self._golden_status = ""
        self.goldenChanged.emit()
        self._validate()

    def _selected_tweak(self) -> dict:
        if 0 <= self._selected < len(self._tweaks):
            return self._tweaks[self._selected]
        return {}

    def _set_status(self, text: str) -> None:
        self._status = text
        self.statusChanged.emit()

    # ------------------------------------------------------------- properties
    @Property(QObject, constant=True)
    def tweakModel(self):
        return self._model

    @Property(str, notify=metaChanged)
    def title(self):
        return self._meta["title"]

    @Property(str, notify=metaChanged)
    def author(self):
        return self._meta["author"]

    @Property(str, notify=metaChanged)
    def description(self):
        return self._meta["description"]

    @Property(str, notify=metaChanged)
    def formatVersion(self):
        return self._format

    @Property(int, notify=tweaksChanged)
    def tweakCount(self):
        return len(self._tweaks)

    @Property(int, notify=tweaksChanged)
    def defaultOnCount(self):
        return sum(1 for tweak in self._tweaks if bool(tweak.get("default", False)))

    @Property(int, notify=selectedChanged)
    def selectedIndex(self):
        return self._selected

    @Property(bool, notify=selectedChanged)
    def hasSelection(self):
        return 0 <= self._selected < len(self._tweaks)

    @Property(str, notify=selectedChanged)
    def selLabel(self):
        return str(self._selected_tweak().get("label", ""))

    @Property(str, notify=selectedChanged)
    def selId(self):
        return str(self._selected_tweak().get("id", ""))

    @Property(str, notify=selectedChanged)
    def selDescription(self):
        return str(self._selected_tweak().get("description", ""))

    @Property(bool, notify=selectedChanged)
    def selDefault(self):
        return bool(self._selected_tweak().get("default", False))

    @Property(str, notify=selectedChanged)
    def selMinVersion(self):
        return str(self._selected_tweak().get("min_version", ""))

    @Property(str, notify=selectedChanged)
    def selMaxVersion(self):
        return str(self._selected_tweak().get("max_version", ""))

    @Property(str, notify=selectedChanged)
    def selRisk(self):
        tweak = self._selected_tweak()
        return risk_label(tweak) if tweak else "Low"

    @Property(int, notify=selectedChanged)
    def selWritesOffCount(self):
        writes = self._selected_tweak().get("writes_off")
        return len(writes) if isinstance(writes, list) else 0

    @Property(str, notify=selectedChanged)
    def selControlType(self):
        control = self._selected_tweak().get("control")
        return control.get("type", "switch") if isinstance(control, dict) else "switch"

    @Property(str, notify=selectedChanged)
    def selCtrlMin(self):
        control = self._selected_tweak().get("control") or {}
        return str(control.get("min", 0))

    @Property(str, notify=selectedChanged)
    def selCtrlMax(self):
        control = self._selected_tweak().get("control") or {}
        return str(control.get("max", 1))

    @Property(str, notify=selectedChanged)
    def selCtrlStep(self):
        control = self._selected_tweak().get("control") or {}
        return str(control.get("step", 0.1))

    @Property(str, notify=selectedChanged)
    def selCtrlDefault(self):
        control = self._selected_tweak().get("control") or {}
        return str(control.get("default", ""))

    @Property(str, notify=selectedChanged)
    def selCtrlMaxLength(self):
        control = self._selected_tweak().get("control") or {}
        return str(control.get("max_length", 200))

    @Property(str, notify=selectedChanged)
    def selChoices(self):
        control = self._selected_tweak().get("control") or {}
        lines = []
        for choice in control.get("choices") or []:
            if not isinstance(choice, dict):
                continue
            lines.append(f"{choice.get('label', '')} = "
                         f"{json.dumps(choice.get('value'), ensure_ascii=False)}")
        return "\n".join(lines)

    def _writes_by_state(self, off: bool):
        tweak = self._selected_tweak()
        writes = tweak.get("writes_off" if off else "writes")
        if not isinstance(writes, list):
            return []
        result = []
        for index, write in enumerate(writes):
            if not isinstance(write, dict):
                continue
            values = []
            for key, value in (write.get("values") or {}).items():
                values.append({"key": key, "valueText": json.dumps(value, ensure_ascii=False)})
            result.append({
                "index": index,
                "type": write.get("type", "plist"),
                "path": write.get("path", ""),
                "owner": int(write.get("owner", 501)),
                "source": write.get("source", ""),
                "risk": RISK_LABELS[write_risk(write)],
                "values": values,
            })
        return result

    @Property("QVariantList", notify=selectedChanged)
    def selectedWrites(self):
        return self._writes_by_state(False)

    @Property("QVariantList", notify=selectedChanged)
    def selectedWritesOff(self):
        return self._writes_by_state(True)

    @Property(int, notify=selectedChanged)
    def selectedWriteCount(self):
        return len(self.selectedWrites)

    @Property("QVariantList", notify=issuesChanged)
    def issues(self):
        return self._issues

    @Property(int, notify=issuesChanged)
    def errorCount(self):
        return sum(1 for item in self._issues if item["severity"] == "error")

    @Property(int, notify=issuesChanged)
    def warningCount(self):
        return sum(1 for item in self._issues if item["severity"] == "warning")

    @Property(str, notify=statusChanged)
    def status(self):
        return self._status

    @Property(bool, notify=dirtyChanged)
    def dirty(self):
        return self._dirty

    @Property(str, notify=fileNameChanged)
    def fileName(self):
        return os.path.basename(self._path) if self._path else "Unsaved template"

    @Property(str, notify=fileNameChanged)
    def filePath(self):
        return self._path or ""

    @Property(str, notify=goldenChanged)
    def goldenStatus(self):
        return self._golden_status

    @Property(bool, notify=goldenChanged)
    def goldenOk(self):
        return self._golden_ok

    @Property(bool, constant=True)
    def goldenAvailable(self):
        return self._golden_available

    # ------------------------------------------------------------------ meta
    @Slot(str, str)
    def setMeta(self, field, value):
        if field not in self._meta:
            return
        self._meta[field] = value
        self.metaChanged.emit()
        self._touch()

    # --------------------------------------------------------------- tweaks
    @Slot(str)
    def addTweak(self, kind):
        kind = kind if kind in KINDS else "switch"
        base_id = _slug(f"new-{kind}")
        tweak_id, number = base_id, 1
        existing = {tweak.get("id") for tweak in self._tweaks}
        while tweak_id in existing:
            number += 1
            tweak_id = f"{base_id}-{number}"
        label = {"switch": "New Switch", "slider": "New Slider",
                 "text": "New Text", "choice": "New Choice"}[kind]
        tweak = {"id": tweak_id, "label": label, "description": "", "default": False,
                 "writes": [{"type": "plist", "path": MANAGED,
                             "values": {"YourKey": True}}]}
        if kind == "slider":
            tweak["control"] = {"type": "slider", "min": 0, "max": 1, "step": 0.1, "default": 0.5}
            tweak["writes"][0]["values"] = {"YourKey": "$value"}
        elif kind == "text":
            tweak["control"] = {"type": "text", "default": "", "max_length": 200}
            tweak["writes"][0]["values"] = {"YourKey": "$value"}
        elif kind == "choice":
            tweak["control"] = {"type": "choice", "default": 0,
                                "choices": [{"label": "Option 1", "value": 1},
                                            {"label": "Option 2", "value": 2}]}
            tweak["writes"][0]["values"] = {"YourKey": "$value"}
        else:
            tweak["writes_off"] = [{"type": "plist", "path": MANAGED,
                                    "values": {"YourKey": False}}]
        self._tweaks.append(tweak)
        self._selected = len(self._tweaks) - 1
        self.selectedChanged.emit()
        self._touch(model=True)
        self._set_status(f"Added {label.lower()}")

    @Slot(int)
    def selectTweak(self, index):
        if index == self._selected:
            return
        self._selected = index if 0 <= index < len(self._tweaks) else -1
        self.selectedChanged.emit()

    @Slot(int)
    def removeTweak(self, index):
        if not 0 <= index < len(self._tweaks):
            return
        label = self._tweaks[index].get("label", "tweak")
        del self._tweaks[index]
        if self._selected == index:
            self._selected = min(index, len(self._tweaks) - 1)
        elif self._selected > index:
            self._selected -= 1
        self.selectedChanged.emit()
        self._touch(model=True)
        self._set_status(f"Removed {label}")

    @Slot(int, int)
    def moveTweak(self, index, delta):
        target = index + delta
        if not (0 <= index < len(self._tweaks) and 0 <= target < len(self._tweaks)):
            return
        self._tweaks[index], self._tweaks[target] = self._tweaks[target], self._tweaks[index]
        self._selected = target
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(str, str)
    def setSelectedText(self, field, value):
        tweak = self._selected_tweak()
        if not tweak or field not in ("label", "id", "description", "min_version", "max_version"):
            return
        tweak[field] = value
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(bool)
    def setSelectedDefault(self, value):
        tweak = self._selected_tweak()
        if not tweak:
            return
        tweak["default"] = bool(value)
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(str)
    def setControlType(self, kind):
        tweak = self._selected_tweak()
        if not tweak:
            return
        if kind == "switch":
            tweak.pop("control", None)
        elif kind == "slider":
            tweak["control"] = {"type": "slider", "min": 0, "max": 1, "step": 0.1, "default": 0.5}
        elif kind == "text":
            tweak["control"] = {"type": "text", "default": "", "max_length": 200}
        elif kind == "choice":
            tweak["control"] = {"type": "choice", "default": 0,
                                "choices": [{"label": "Option 1", "value": 1},
                                            {"label": "Option 2", "value": 2}]}
        else:
            return
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(str, str)
    def setControlNumber(self, field, text):
        tweak = self._selected_tweak()
        control = tweak.get("control") if tweak else None
        if not isinstance(control, dict) or field not in ("min", "max", "step"):
            return
        try:
            value = float(text)
        except ValueError:
            self._set_status(f"{field} must be a number")
            return
        control[field] = int(value) if value.is_integer() else value
        self.selectedChanged.emit()
        self._touch()

    @Slot(str)
    def setControlDefault(self, text):
        tweak = self._selected_tweak()
        control = tweak.get("control") if tweak else None
        if not isinstance(control, dict):
            return
        if control.get("type") == "text":
            control["default"] = text[: int(control.get("max_length", 200))]
        else:
            try:
                value = float(text)
            except ValueError:
                self._set_status("The default must be a number")
                return
            control["default"] = int(value) if value.is_integer() else value
        self.selectedChanged.emit()
        self._touch()

    @Slot(str)
    def setMaxLength(self, text):
        tweak = self._selected_tweak()
        control = tweak.get("control") if tweak else None
        if not isinstance(control, dict):
            return
        try:
            control["max_length"] = max(1, min(1000, int(text)))
        except ValueError:
            self._set_status("max_length must be a number")
            return
        self.selectedChanged.emit()
        self._touch()

    @Slot(str)
    def setChoices(self, text):
        tweak = self._selected_tweak()
        control = tweak.get("control") if tweak else None
        if not isinstance(control, dict) or control.get("type") != "choice":
            return
        choices = []
        for line in text.splitlines():
            if not line.strip():
                continue
            label, _, raw = line.partition("=")
            label = label.strip()
            if not label:
                continue
            raw = raw.strip()
            try:
                value = json.loads(raw)
            except ValueError:
                value = raw
            choices.append({"label": label, "value": value})
        if not choices:
            self._set_status("A choice needs at least one row")
            return
        control["choices"] = choices
        control["default"] = min(int(control.get("default", 0)), len(choices) - 1)
        self.selectedChanged.emit()
        self._touch()

    # ---------------------------------------------------------------- writes
    def _write_list(self, off: bool):
        tweak = self._selected_tweak()
        if not tweak:
            return None
        key = "writes_off" if off else "writes"
        writes = tweak.setdefault(key, [])
        if not isinstance(writes, list):
            tweak[key] = writes = []
        return writes

    @Slot(str, bool)
    def addWrite(self, kind, off):
        writes = self._write_list(off)
        if writes is None:
            return
        if kind == "plist":
            writes.append({"type": "plist", "path": MANAGED, "values": {"YourKey": True}})
        elif kind == "file":
            writes.append({"type": "file",
                           "path": "/var/mobile/Library/Preferences/com.example.plist",
                           "source": ""})
        elif kind == "empty":
            writes.append({"type": "empty",
                           "path": "/var/mobile/Library/Preferences/com.example.plist"})
        else:
            return
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(int, bool)
    def removeWrite(self, index, off):
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if not isinstance(writes, list) or not 0 <= index < len(writes):
            return
        del writes[index]
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(int, str, str, bool)
    def setWriteField(self, index, field, value, off):
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if not isinstance(writes, list) or not 0 <= index < len(writes):
            return
        write = writes[index]
        if field == "type" and value in ("plist", "file", "empty"):
            write["type"] = value
            write.pop("values", None)
            write.pop("source", None)
            if value == "plist":
                write["values"] = {"YourKey": True}
            elif value == "file":
                write["source"] = ""
        elif field == "path":
            write["path"] = value
        elif field == "source":
            write["source"] = value
        elif field == "owner":
            write["owner"] = 0 if str(value) == "0" else 501
        else:
            return
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(int, int, str, str, bool)
    def setWriteValue(self, write_index, key_index, key, text, off):
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if not isinstance(writes, list) or not 0 <= write_index < len(writes):
            return
        write = writes[write_index]
        values = write.get("values")
        if not isinstance(values, dict):
            return
        items = list(values.items())
        if not 0 <= key_index < len(items):
            return
        key = key.strip()
        if not key:
            return
        items[key_index] = (key, self._parse_value(text))
        write["values"] = dict(items)
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(int, bool)
    def addWriteValue(self, write_index, off):
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if not isinstance(writes, list) or not 0 <= write_index < len(writes):
            return
        values = writes[write_index].setdefault("values", {})
        if not isinstance(values, dict):
            writes[write_index]["values"] = values = {}
        key, number = "NewKey", 1
        while key in values:
            number += 1
            key = f"NewKey{number}"
        values[key] = True
        self.selectedChanged.emit()
        self._touch(model=True)

    @Slot(int, int, bool)
    def removeWriteValue(self, write_index, key_index, off):
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if not isinstance(writes, list) or not 0 <= write_index < len(writes):
            return
        values = writes[write_index].get("values")
        if not isinstance(values, dict):
            return
        items = list(values.items())
        if 0 <= key_index < len(items):
            del items[key_index]
            writes[write_index]["values"] = dict(items)
            self.selectedChanged.emit()
            self._touch(model=True)

    @staticmethod
    def _parse_value(text: str):
        text = text.strip()
        if not text:
            return ""
        try:
            return json.loads(text)
        except ValueError:
            return text

    # ----------------------------------------------------------------- files
    @Slot(int, str, bool)
    def attachFile(self, write_index, url, off):
        path = QUrl(url).toLocalFile() or str(url)
        try:
            data = Path(path).read_bytes()
        except OSError as error:
            self._set_status(f"Cannot read the file: {error}")
            return
        if len(data) > 4 * 1024 * 1024:
            self._set_status("A template file must be 4 MB or smaller")
            return
        base = os.path.basename(path)
        name, number = f"files/{base}", 1
        while name in self._files and self._files[name] != data:
            stem, suffix = os.path.splitext(base)
            number += 1
            name = f"files/{stem}-{number}{suffix}"
        self._files[name] = data
        writes = self._selected_tweak().get("writes_off" if off else "writes")
        if isinstance(writes, list) and 0 <= write_index < len(writes):
            writes[write_index]["source"] = name
        self.selectedChanged.emit()
        self._touch(model=True)
        self._set_status(f"Attached {name}")

    # -------------------------------------------------------------- template
    @Slot(str, str, str, str)
    def replaceMeta(self, title, author, description, version):
        self._meta = {"title": title, "author": author, "description": description}
        self._format = version or "3"
        self.metaChanged.emit()
        self._touch()

    def _reset(self) -> None:
        self._config = {}
        self._tweaks = []
        self._files = {}
        self._path = None
        self._selected = -1
        self._meta = {"title": "Untitled Template", "author": "", "description": ""}
        self._format = "3"
        self._dirty = False
        self._refresh()
        self.metaChanged.emit()
        self.tweaksChanged.emit()
        self.selectedChanged.emit()
        self.fileNameChanged.emit()
        self.dirtyChanged.emit()
        self._validate()
        self._golden_status = ""
        self._golden_ok = False
        self.goldenChanged.emit()

    @Slot()
    def newTemplate(self):
        self._reset()
        self._set_status("New template")

    @Slot(str)
    def openUrl(self, url):
        path = QUrl(url).toLocalFile() or str(url)
        try:
            config, files = archive.load(path)
        except archive.ArchiveError as error:
            self._set_status(str(error))
            return
        self._config = dict(config)
        self._files = files
        self._path = path
        self._tweaks = [self._normalise(item) for item in config.get("tweaks") or []
                        if isinstance(item, dict)]
        self._meta = {
            "title": str(config.get("title", "")),
            "author": str(config.get("author", "")),
            "description": str(config.get("description", "")),
        }
        self._format = str(config.get("format_version", "3"))
        self._selected = 0 if self._tweaks else -1
        self._dirty = False
        self._refresh()
        self.metaChanged.emit()
        self.tweaksChanged.emit()
        self.selectedChanged.emit()
        self.fileNameChanged.emit()
        self.dirtyChanged.emit()
        self._validate()
        self._golden_status = ""
        self._golden_ok = False
        self.goldenChanged.emit()
        errors = sum(1 for item in self._issues if item["severity"] == "error")
        self._set_status(f"Opened {os.path.basename(path)} - {len(self._tweaks)} tweaks"
                         + (f", {errors} errors" if errors else ""))

    @staticmethod
    def _normalise(tweak: dict) -> dict:
        tweak.setdefault("id", "")
        tweak.setdefault("label", "")
        tweak.setdefault("description", "")
        tweak.setdefault("default", False)
        tweak.setdefault("writes", [])
        return tweak

    @Slot(str, result=bool)
    def saveUrl(self, url):
        path = QUrl(url).toLocalFile() or str(url)
        if path and not path.lower().endswith(".batter"):
            path += ".batter"
        self._validate()
        errors = [item for item in self._issues if item["severity"] == "error"]
        if errors:
            self._set_status(f"Fix {len(errors)} error"
                             f"{'' if len(errors) == 1 else 's'} before saving")
            return False
        try:
            archive.save(path, self._config_dict(), self._files)
        except archive.ArchiveError as error:
            self._set_status(str(error))
            return False
        self._path = path
        self._dirty = False
        self.fileNameChanged.emit()
        self.dirtyChanged.emit()
        self._set_status(f"Saved {self.fileName} - {len(self._tweaks)} tweaks")
        self.verifyWithGoldenNugget()
        return True

    @Slot()
    def verifyWithGoldenNugget(self):
        ok, message = golden.verify(self._config_dict(), self._files)
        self._golden_ok = ok
        self._golden_status = message
        self.goldenChanged.emit()
        self._set_status(message)

    @Slot()
    def validateNow(self):
        self._validate()
        errors, warnings = self.errorCount, self.warningCount
        if errors:
            self._set_status(f"{errors} error{'' if errors == 1 else 's'}, "
                             f"{warnings} warning{'' if warnings == 1 else 's'}")
        else:
            self._set_status(f"Template is valid - {warnings} warning"
                             f"{'' if warnings == 1 else 's'}")
