"""GoldenNugget's format-3 .batter rules, copied from its loader.

The rules mirror ``src/tweaks/posterboard/community_tweaks.py`` in
GoldenNugget: limits, path safety, write shapes and the risk rating.  The
optional check in ``golden.py`` runs GoldenNugget's own parser on top.
"""
from __future__ import annotations

import posixpath
import re

MAX_TWEAKS = 64
MAX_WRITES = 32
MAX_SOURCE_BYTES = 4 * 1024 * 1024
ID_PATTERN = re.compile(r"^[A-Za-z0-9][A-Za-z0-9_.-]{0,63}$")
VERSION_PATTERN = re.compile(r"^\d{1,2}(\.\d{1,2}){0,2}$")
VALUE_TOKEN = "$value"

ALLOWED_PREFIXES = (
    "/var/Managed Preferences/",
    "/var/mobile/",
    "/var/preferences/",
    "/var/db/",
    "/var/root/",
    "/var/MobileDevice/",
    "/var/containers/",
)
MANAGED_PREFIX = "/var/Managed Preferences/"
SYSTEM_PREFIXES = (
    "/var/db/",
    "/var/root/",
    "/var/preferences/",
    "/var/MobileDevice/",
    "/var/containers/",
)
BLOCKED_PREFIXES = (
    "/var/root/Library/Lockdown/",
    "/var/mobile/Library/Preferences/com.apple.purplebuddy.plist",
    "/var/Managed Preferences/mobile/com.apple.purplebuddy.plist",
    "/var/mobile/Library/Backup/",
)

RISK_LOW, RISK_MEDIUM, RISK_HIGH = 1, 2, 3
RISK_LABELS = {RISK_LOW: "Low", RISK_MEDIUM: "Medium", RISK_HIGH: "High"}

WRITE_TYPES = ("plist", "file", "empty")
CONTROL_TYPES = ("slider", "text", "choice")


def issue(severity: str, where: str, text: str) -> dict:
    return {"severity": severity, "where": where, "text": text}


def path_error(path) -> str | None:
    """Return a problem with ``path``, or None when GoldenNugget accepts it."""
    if not isinstance(path, str) or not path.startswith("/var/"):
        return "Paths must be absolute and start with /var/."
    if posixpath.normpath(path) != path or "\0" in path or path.endswith("/"):
        return "Paths may not contain '..', '//' or a trailing slash."
    if not path.startswith(ALLOWED_PREFIXES):
        return "GoldenNugget cannot write to this location."
    if path.startswith(BLOCKED_PREFIXES):
        return "This file is protected and cannot be changed by a template."
    return None


def write_risk(write: dict) -> int:
    path = write.get("path", "")
    if path.startswith(SYSTEM_PREFIXES):
        return RISK_HIGH
    if write.get("type") != "plist" or not path.startswith(MANAGED_PREFIX):
        return RISK_MEDIUM
    return RISK_LOW


def tweak_risk(tweak: dict) -> int:
    writes = list(tweak.get("writes") or []) + list(tweak.get("writes_off") or [])
    return max((write_risk(write) for write in writes), default=RISK_LOW)


def risk_label(tweak: dict) -> str:
    return RISK_LABELS[tweak_risk(tweak)]


def path_summary(tweak: dict) -> str:
    paths = []
    for write in list(tweak.get("writes") or []) + list(tweak.get("writes_off") or []):
        path = write.get("path") if isinstance(write, dict) else None
        if isinstance(path, str) and path not in paths:
            paths.append(path)
    if not paths:
        return "No writes yet"
    first = paths[0].replace("/var/Managed Preferences/mobile/", "")
    if len(paths) > 1:
        return f"{first}  +{len(paths) - 1}"
    return first


def _check_plist_value(value, depth: int = 0) -> str | None:
    if depth > 16:
        return "Plist values are nested too deeply."
    if isinstance(value, dict):
        if not all(isinstance(key, str) for key in value):
            return "Plist keys must be text."
        for item in value.values():
            problem = _check_plist_value(item, depth + 1)
            if problem:
                return problem
    elif isinstance(value, list):
        for item in value:
            problem = _check_plist_value(item, depth + 1)
            if problem:
                return problem
    elif value is None or not isinstance(value, (str, int, float, bool)):
        return "Plist values cannot be null."
    return None


def _has_value_token(value) -> bool:
    if isinstance(value, dict):
        return any(_has_value_token(item) for item in value.values())
    if isinstance(value, list):
        return any(_has_value_token(item) for item in value)
    return value == VALUE_TOKEN


def _validate_control(tweak: dict, where: str, issues: list) -> None:
    control = tweak.get("control")
    if not isinstance(control, dict):
        for write in list(tweak.get("writes") or []) + list(tweak.get("writes_off") or []):
            if isinstance(write, dict) and _has_value_token(write.get("values")):
                issues.append(issue("warning", where,
                                    "'$value' is used but this tweak has no control."))
        return
    kind = control.get("type")
    if kind not in CONTROL_TYPES:
        issues.append(issue("error", where, "Controls are slider, text or choice."))
        return
    if kind == "slider":
        numbers = []
        for key, default in (("min", 0), ("max", 1), ("step", 1)):
            value = control.get(key, default)
            if isinstance(value, bool) or not isinstance(value, (int, float)):
                issues.append(issue("error", where, f"Slider {key} must be a number."))
                return
            numbers.append(value)
        low, high, step = numbers
        if low >= high:
            issues.append(issue("error", where, "A slider needs min below max."))
        if step <= 0:
            issues.append(issue("error", where, "A slider needs a positive step."))
        default = control.get("default", low)
        if isinstance(default, bool) or not isinstance(default, (int, float)):
            issues.append(issue("error", where, "Slider default must be a number."))
    elif kind == "text":
        limit = control.get("max_length", 200)
        if isinstance(limit, bool) or not isinstance(limit, int) or not 0 < limit <= 1000:
            issues.append(issue("error", where, "max_length must be between 1 and 1000."))
        if not isinstance(control.get("default", ""), str):
            issues.append(issue("error", where, "A text default must be text."))
    else:
        choices = control.get("choices")
        if not isinstance(choices, list) or not 0 < len(choices) <= 50:
            issues.append(issue("error", where, "A choice needs between 1 and 50 choices."))
            return
        for choice in choices:
            if not isinstance(choice, dict) or "value" not in choice:
                issues.append(issue("error", where, "Each choice needs a label and a value."))
                continue
            label = choice.get("label")
            if not isinstance(label, str) or not label.strip() or len(label) > 80:
                issues.append(issue("error", where, "Choice labels are short text."))
            problem = _check_plist_value(choice.get("value"))
            if problem:
                issues.append(issue("error", where, problem))
        index = control.get("default", 0)
        if isinstance(index, bool) or not isinstance(index, int) or not 0 <= index < len(choices):
            issues.append(issue("error", where, "A choice default is the index of a choice."))


def _validate_write(write, where: str, files: dict, issues: list) -> None:
    if not isinstance(write, dict):
        issues.append(issue("error", where, "Each write must be an object."))
        return
    kind = write.get("type")
    if kind not in WRITE_TYPES:
        issues.append(issue("error", where, "Writes are plist, file or empty."))
        return
    path = write.get("path")
    problem = path_error(path)
    if problem:
        issues.append(issue("error", where, problem))
    owner = write.get("owner", 501)
    if owner not in (0, 501) or isinstance(owner, bool):
        issues.append(issue("error", where, "The owner is 501 (mobile) or 0 (root)."))
    if kind == "plist":
        values = write.get("values")
        if not isinstance(values, dict) or not values:
            issues.append(issue("error", where, "A plist write needs at least one key."))
            return
        problem = _check_plist_value(values)
        if problem:
            issues.append(issue("error", where, problem))
    elif kind == "file":
        source = write.get("source")
        if not isinstance(source, str) or not source or posixpath.normpath(source) != source \
                or source.startswith(("/", "../")) or source == "..":
            issues.append(issue("error", where, "A file write needs a source inside the template."))
        elif source not in files:
            issues.append(issue("error", where, f"Attach the file '{source}' to the template."))
        elif len(files[source]) > MAX_SOURCE_BYTES:
            issues.append(issue("error", where, "A template file must be 4 MB or smaller."))


def _validate_tweak(tweak, index: int, files: dict, seen_ids: set, issues: list) -> None:
    if not isinstance(tweak, dict):
        issues.append(issue("error", f"Tweak {index + 1}", "Each tweak must be an object."))
        return
    label = tweak.get("label") or ""
    shown = f"Tweak {index + 1}"
    if isinstance(label, str) and label.strip():
        shown = f"Tweak {index + 1} - {label.strip()[:28]}"
    where = shown
    tweak_id = tweak.get("id")
    if not isinstance(tweak_id, str) or not ID_PATTERN.match(tweak_id):
        issues.append(issue("error", where,
                            "Each tweak needs an id of letters, digits, '.', '_' or '-'."))
    elif tweak_id in seen_ids:
        issues.append(issue("error", where, f"The id '{tweak_id}' is used twice."))
    else:
        seen_ids.add(tweak_id)
    if not isinstance(label, str) or not label.strip() or len(label) > 80:
        issues.append(issue("error", where, "Every tweak needs a label of at most 80 characters."))
    description = tweak.get("description", "")
    if not isinstance(description, str) or len(description) > 500:
        issues.append(issue("error", where, "The description may have at most 500 characters."))
    if not isinstance(tweak.get("default", False), bool):
        issues.append(issue("error", where, "Default must be true or false."))
    for key in ("min_version", "max_version"):
        value = tweak.get(key, "")
        if not isinstance(value, str) or (value and not VERSION_PATTERN.match(value)):
            issues.append(issue("error", where, "iOS versions look like 18 or 18.4."))
    low, high = tweak.get("min_version", ""), tweak.get("max_version", "")
    if low and high and VERSION_PATTERN.match(low) and VERSION_PATTERN.match(high):
        if tuple(int(p) for p in low.split(".")) > tuple(int(p) for p in high.split(".")):
            issues.append(issue("error", where, "min_version is above max_version."))
    _validate_control(tweak, where, issues)
    writes = tweak.get("writes")
    writes_off = tweak.get("writes_off", [])
    if not isinstance(writes, list) or not writes or not isinstance(writes_off, list):
        issues.append(issue("error", where, "A tweak needs between 1 and 32 writes."))
        return
    if len(writes) + len(writes_off) > MAX_WRITES:
        issues.append(issue("error", where, "A tweak may have at most 32 writes."))
    for write in writes:
        _validate_write(write, where, files, issues)
    for write in writes_off:
        _validate_write(write, where, files, issues)


def validate_config(config: dict, files: dict | None = None) -> list[dict]:
    """Every problem the GoldenNugget loader would refuse, plus safety notes."""
    files = files or {}
    issues: list[dict] = []
    if not isinstance(config, dict):
        return [issue("error", "Header", "config.json must be an object.")]
    title = config.get("title")
    if not isinstance(title, str) or not title.strip():
        issues.append(issue("error", "Header", "The template needs a title."))
    author = config.get("author")
    if not isinstance(author, str) or not author.strip():
        issues.append(issue("error", "Header", "The template needs an author name."))
    description = config.get("description", "")
    if not isinstance(description, str):
        issues.append(issue("error", "Header", "The description must be text."))
    version = str(config.get("format_version", ""))
    if version != "3":
        issues.append(issue("warning", "Header",
                            "TemplateBuild edits format 3 templates; this one says format "
                            f"{version or 'none'}."))
    tweaks = config.get("tweaks")
    if not isinstance(tweaks, list):
        issues.append(issue("error", "Header", "A format 3 template needs a tweaks list."))
        return issues
    if len(tweaks) > MAX_TWEAKS:
        issues.append(issue("error", "Tweaks", "A template may have at most 64 tweaks."))
    if not tweaks:
        issues.append(issue("warning", "Tweaks", "Add a tweak to give the template a switch."))
    seen_ids: set = set()
    whole_files: dict = {}
    plist_paths: set = set()
    for index, tweak in enumerate(tweaks):
        _validate_tweak(tweak, index, files, seen_ids, issues)
        if not isinstance(tweak, dict):
            continue
        for write in list(tweak.get("writes") or []) + list(tweak.get("writes_off") or []):
            if not isinstance(write, dict):
                continue
            kind, path = write.get("type"), write.get("path")
            if not isinstance(path, str):
                continue
            if kind == "plist":
                if path in whole_files:
                    issues.append(issue("error", f"Tweak {index + 1}",
                                        f"Another tweak replaces {path} as a whole file."))
                plist_paths.add(path)
            elif kind in ("file", "empty"):
                source = write.get("source", "") if kind == "file" else ""
                if path in plist_paths:
                    issues.append(issue("error", f"Tweak {index + 1}",
                                        f"Another tweak writes plist keys to {path}."))
                if path in whole_files and whole_files[path] != source:
                    issues.append(issue("error", f"Tweak {index + 1}",
                                        f"Another tweak replaces {path} with different contents."))
                whole_files[path] = source
    return issues
