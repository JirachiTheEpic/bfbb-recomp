#!/usr/bin/env python3
"""Verify an extracted GameCube release of Battle for Bikini Bottom."""

from __future__ import annotations

import hashlib
import struct
import sys
from pathlib import Path

GAME_ID = "GQPE78"
DOL_SHA1 = "306526d90b48e99894c3138f5fc8f2716d9fecf6"
GAMECUBE_MAGIC = b"\xc2\x33\x9f\x3d"


class VerificationError(Exception):
    """The extracted game is missing, damaged, or for a different release."""


def sha1_file(path: Path) -> str:
    digest = hashlib.sha1()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def verify_game(
    root: Path,
    game_id: str = GAME_ID,
    dol_sha1: str = DOL_SHA1,
) -> dict:
    """Check the extracted files and return information about the release."""
    root = Path(root)
    if not root.is_dir():
        raise VerificationError(f"game directory not found: {root}")

    boot_path = root / "sys" / "boot.bin"
    dol_path = root / "sys" / "main.dol"
    files_path = root / "files"

    if not boot_path.is_file():
        raise VerificationError(f"missing {boot_path}")
    if not dol_path.is_file():
        raise VerificationError(f"missing {dol_path}")
    if not files_path.is_dir():
        raise VerificationError(f"missing {files_path}")

    boot = boot_path.read_bytes()
    if len(boot) < 0x60:
        raise VerificationError(f"{boot_path} is too small to be a GameCube boot header")

    try:
        disc_id = boot[0:6].decode("ascii")
    except UnicodeDecodeError as error:
        raise VerificationError(f"{boot_path} has a non-ASCII disc ID") from error

    if disc_id != game_id:
        raise VerificationError(
            f"unsupported disc ID '{disc_id}'; this project needs {game_id} "
            "(SpongeBob SquarePants: Battle for Bikini Bottom, NTSC-U GameCube)"
        )

    if boot[0x1C:0x20] != GAMECUBE_MAGIC:
        raise VerificationError(
            f"{boot_path} is not a GameCube disc image "
            f"(expected magic {GAMECUBE_MAGIC.hex()}, found {boot[0x1C:0x20].hex()})"
        )

    title = boot[0x20:0x60].split(b"\0", 1)[0].decode("ascii", errors="replace").strip()
    if not title:
        title = game_id

    if dol_path.stat().st_size < 0x100:
        raise VerificationError(f"{dol_path} is too small to be a DOL executable")

    actual_sha1 = sha1_file(dol_path)
    if actual_sha1.lower() != dol_sha1.lower():
        raise VerificationError(
            "unsupported main.dol: "
            f"SHA-1 is {actual_sha1}, expected {dol_sha1} for the NTSC-U GQPE78 release"
        )

    entry_point = struct.unpack_from(">I", dol_path.read_bytes()[:0x100], 0xE0)[0]

    return {
        "title": title,
        "disc_id": disc_id,
        "entry_point": entry_point,
        "dol_sha1": actual_sha1,
        "dol_sha256": sha256_file(dol_path),
        "root": root,
    }


def main(argv: list[str]) -> int:
    if len(argv) != 2 or argv[1] in ("-h", "--help"):
        print(f"usage: {Path(argv[0]).name} <extracted-game-directory>", file=sys.stderr)
        return 0 if len(argv) == 2 else 2

    try:
        info = verify_game(Path(argv[1]))
    except VerificationError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    print(f"Verified game:  {info['title']}")
    print(f"Disc ID:        {info['disc_id']}")
    print("Platform:       GameCube")
    print(f"Entry point:    0x{info['entry_point']:08X}")
    print(f"main.dol SHA-1: {info['dol_sha1']}")
    print(f"main.dol SHA-256: {info['dol_sha256']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
