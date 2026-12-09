#!/usr/bin/env python3
"""Metadata template, Windows-1252 packaging and the version in every place."""

from __future__ import annotations

import pathlib
import re
import sys
import xml.etree.ElementTree as ET

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "cmake"))
from write_win_metadata import DEFAULT_BASE_URL, to_windows_1252  # noqa: E402


def fail(message: str) -> int:
    print(message, file=sys.stderr)
    return 1


def main() -> int:
    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\(logshare_pi VERSION (\d+)\.(\d+)\.(\d+) ", cmake)
    if not match:
        return fail("CMakeLists.txt: no project(logshare_pi VERSION x.y.z)")
    major, minor, patch = match.groups()
    version = f"{major}.{minor}.{patch}"

    rc = (ROOT / "src" / "logshare_pi.rc").read_text(encoding="utf-8")
    if f"FILEVERSION {major},{minor},{patch},0" not in rc or f'"FileVersion", "{version}"' not in rc:
        return fail(f"logshare_pi.rc is not at {version}")
    pi = (ROOT / "src" / "logshare_pi.cpp").read_text(encoding="utf-8")
    for part, value in (("Major", major), ("Minor", minor), ("Patch", patch)):
        if f"GetPlugInVersion{part}() {{ return {value}; }}" not in pi:
            return fail(f"logshare_pi.cpp: GetPlugInVersion{part} is not {value}")
    changelog = (ROOT / "CHANGELOG.md").read_text(encoding="utf-8")
    if f"## [{version}]" not in changelog and "## [Unreleased]" not in changelog:
        return fail(f"CHANGELOG.md has no [{version}] or [Unreleased] section")

    template = (ROOT / "cmake" / "metadata.xml.in").read_text(encoding="utf-8")
    name = f"logshare_pi-{version}_msvc-wx32-10-x86.tar.gz"
    rendered = (
        template.replace("@LOGSHARE_PKG_VERSION@", version)
        .replace("@LOGSHARE_TARGET@", "msvc-wx32")
        .replace("@LOGSHARE_TARGET_VERSION@", "10")
        .replace("@LOGSHARE_TARGET_ARCH@", "x86")
        .replace("@LOGSHARE_TARBALL_URL@", f"{DEFAULT_BASE_URL}/{name}")
    )
    if "@" in rendered.replace("@LOGSHARE", ""):
        return fail("metadata.xml.in has an unknown @placeholder@")
    root = ET.fromstring(rendered.encode("utf-8"))
    expected = {
        "name": "LogShare",
        "version": version,
        "api-version": "1.18",
        "source": "logshare_pi",
        "info-url": "https://github.com/linuzz/logshare_pi",
        "open-source": "yes",
    }
    for tag, value in expected.items():
        if (root.findtext(tag) or "").strip() != value:
            return fail(f"metadata.xml.in: <{tag}> is not {value}")
    packaged = to_windows_1252(rendered)
    if not packaged.startswith(b'<?xml version="1.0" encoding="windows-1252"?>'):
        return fail("packaged Windows metadata does not declare windows-1252")
    if packaged.decode("cp1252") != rendered.replace('encoding="UTF-8"', 'encoding="windows-1252"', 1):
        return fail("Windows-1252 metadata does not round-trip")
    print(f"metadata ok: {version}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
