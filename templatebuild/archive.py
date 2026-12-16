"""Read and write .batter archives (a zip with config.json inside)."""
from __future__ import annotations

import json
import os
import zipfile


class ArchiveError(Exception):
    pass


def load(path: str) -> tuple[dict, dict[str, bytes]]:
    """Return ``(config, files)``. ``files`` are the archive's other entries,
    relative to config.json."""
    try:
        with zipfile.ZipFile(path) as archive:
            names = [name for name in archive.namelist() if not name.endswith("/")]
            config_names = [name for name in names if name.lower().endswith("config.json")]
            if not config_names:
                raise ArchiveError("The archive has no config.json.")
            config_name = min(config_names, key=len)
            base = config_name[: -len("config.json")]
            raw = archive.read(config_name).decode("utf-8")
            try:
                config = json.loads(raw)
            except ValueError as error:
                raise ArchiveError(f"config.json is not valid JSON: {error}") from error
            if not isinstance(config, dict):
                raise ArchiveError("config.json must be an object.")
            files = {}
            for name in names:
                if name == config_name:
                    continue
                relative = name[len(base):] if base and name.startswith(base) else name
                files[relative] = archive.read(name)
            return config, files
    except (OSError, zipfile.BadZipFile) as error:
        raise ArchiveError(f"Cannot open the template: {error}") from error


def save(path: str, config: dict, files: dict[str, bytes]) -> None:
    directory = os.path.dirname(os.path.abspath(path))
    os.makedirs(directory, exist_ok=True)
    partial = path + ".part"
    try:
        with zipfile.ZipFile(partial, "w", zipfile.ZIP_DEFLATED) as archive:
            archive.writestr("config.json",
                             json.dumps(config, indent=2, ensure_ascii=False) + "\n")
            for name, data in sorted(files.items()):
                if name.lower().endswith("config.json"):
                    continue
                archive.writestr(name, data)
        os.replace(partial, path)
    except OSError as error:
        try:
            os.unlink(partial)
        except OSError:
            pass
        raise ArchiveError(f"Cannot save the template: {error}") from error
