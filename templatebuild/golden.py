"""Optional exact check: run GoldenNugget's own template loader."""
from __future__ import annotations

import os
import sys
from pathlib import Path


def find_golden() -> Path | None:
    """Locate a GoldenNugget checkout (env var, or the sibling folder)."""
    env = os.environ.get("GOLDENNUGGET_DIR")
    candidates = [Path(env)] if env else []
    candidates.append(Path(__file__).resolve().parents[2] / "GoldenNugget")
    for candidate in candidates:
        try:
            if (candidate / "src" / "tweaks" / "posterboard" / "community_tweaks.py").is_file():
                return candidate
        except OSError:
            continue
    return None


def verify(config: dict, files: dict[str, bytes]) -> tuple[bool, str]:
    repo = find_golden()
    if repo is None:
        return False, "GoldenNugget was not found next to this app (set GOLDENNUGGET_DIR)."
    if str(repo) not in sys.path:
        sys.path.insert(0, str(repo))
    try:
        from src.tweaks.posterboard.community_tweaks import parse_tweaks
    except Exception as error:  # noqa: BLE001 - any import failure disables the check
        return False, f"GoldenNugget's loader could not be imported: {error}"

    def read_source(relative: str) -> bytes:
        if relative not in files:
            raise ValueError(f"The template does not contain '{relative}'.")
        return files[relative]

    tweaks = config.get("tweaks")
    if not isinstance(tweaks, list):
        tweaks = []
    try:
        parsed = parse_tweaks(tweaks, read_source)
    except Exception as error:  # noqa: BLE001 - the loader raises its own error type
        return False, str(error)
    return True, f"GoldenNugget accepted all {len(parsed)} tweaks."
