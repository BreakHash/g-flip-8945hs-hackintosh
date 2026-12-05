#!/usr/bin/env python3
"""Read-only admission for the historical runtime; build 48 alone is insufficient."""
import json
import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def kernel_matches(loaded, expected_uuid):
    lines = [line for line in loaded.splitlines() if "org.drip.PhxBringup" in line]
    return len(lines) == 1 and re.search(r"(?<![0-9A-Fa-f])" + re.escape(expected_uuid)
                                        + r"(?![0-9A-Fa-f])", lines[0], re.I) is not None


def main():
    expected = json.loads((ROOT / "manifests/runtime-lock.json").read_text())["kernel_uuid"]
    result = subprocess.run(["/usr/bin/kmutil", "showloaded"], capture_output=True, text=True, timeout=20)
    if result.returncode or not kernel_matches(result.stdout, expected):
        raise SystemExit("Historical 2026-12-01 runtime refused: the loaded PhxBringup UUID differs. "
                         "Do not mix build-48 variants or overwrite the current one-shot repair. "
                         "See docs/UPDATE-20261205.md.")
    print("Historical kernel UUID matched; no system changes made.")


if __name__ == "__main__":
    main()
