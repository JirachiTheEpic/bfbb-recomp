#!/usr/bin/env python3
"""Install a default keyboard profile for the GameCube pad, if none exists."""

from __future__ import annotations

import os
import sys
from pathlib import Path


def user_directory() -> Path:
    if sys.platform == "win32":
        base = os.environ.get("LOCALAPPDATA")
        if base:
            return Path(base) / "bfbb-recomp"
        return Path.home() / "AppData" / "Local" / "bfbb-recomp"

    base = os.environ.get("XDG_DATA_HOME")
    if base:
        return Path(base) / "bfbb-recomp"
    return Path.home() / ".local" / "share" / "bfbb-recomp"


def keyboard_bindings() -> dict[str, str]:
    if sys.platform == "win32":
        device = "DInput/0/Keyboard Mouse"
        up, down, left, right, start = "UP", "DOWN", "LEFT", "RIGHT", "RETURN"
    elif sys.platform == "darwin":
        device = "Quartz/0/Keyboard & Mouse"
        up, down, left, right, start = (
            "Up Arrow",
            "Down Arrow",
            "Left Arrow",
            "Right Arrow",
            "Return",
        )
    else:
        device = "XInput2/0/Virtual core pointer"
        up, down, left, right, start = "Up", "Down", "Left", "Right", "Return"

    bindings = {
        "Device": device,
        "Buttons/A": "Z",
        "Buttons/B": "X",
        "Buttons/X": "C",
        "Buttons/Y": "V",
        "Buttons/Z": "F",
        "Buttons/Start": start,
        "Triggers/L": "A",
        "Triggers/R": "S",
        "D-Pad/Up": up,
        "D-Pad/Down": down,
        "D-Pad/Left": left,
        "D-Pad/Right": right,
        "Main Stick/Up": up,
        "Main Stick/Down": down,
        "Main Stick/Left": left,
        "Main Stick/Right": right,
        "Main Stick/Calibration": "100.00",
        "C-Stick/Up": "I",
        "C-Stick/Down": "K",
        "C-Stick/Left": "J",
        "C-Stick/Right": "L",
        "C-Stick/Calibration": "100.00",
    }
    return bindings


def render_profile() -> str:
    bindings = keyboard_bindings()
    lines = ["[GCPad1]"]
    for key, value in bindings.items():
        if key in ("Device", "Main Stick/Calibration", "C-Stick/Calibration"):
            lines.append(f"{key} = {value}")
        else:
            lines.append(f"{key} = `{value}`")
    return "\n".join(lines) + "\n"


def install(force: bool = False) -> int:
    config_dir = user_directory() / "Config"
    destination = config_dir / "GCPadNew.ini"

    if destination.exists() and not force:
        print(f"Input profile already exists: {destination}")
        return 0

    config_dir.mkdir(parents=True, exist_ok=True)
    destination.write_text(render_profile(), encoding="utf-8")
    print(f"Installed default keyboard profile: {destination}")
    print("Keyboard: arrows = stick / D-pad, Z/X/C/V = A/B/X/Y, F = Z, A/S = L/R,")
    print("          I/J/K/L = C-stick, Return = Start.")
    return 0


def main(argv: list[str]) -> int:
    force = False
    for argument in argv[1:]:
        if argument in ("-h", "--help"):
            print(f"usage: {Path(argv[0]).name} [--force]")
            return 0
        if argument == "--force":
            force = True
            continue
        print(f"error: unknown option: {argument}", file=sys.stderr)
        return 2
    return install(force=force)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
