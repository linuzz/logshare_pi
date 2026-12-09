#!/usr/bin/env python3
"""Check the Linux Plugin Manager tarball: UTF-8 metadata, .so and data."""

from __future__ import annotations

import argparse
import re
import struct
import subprocess
import sys
import tarfile
import tempfile
import xml.etree.ElementTree as ET
from pathlib import Path

NAME_RE = re.compile(
    r"^logshare_pi-(?P<version>\d+\.\d+\.\d+)"
    r"(?:\.pr(?P<pr>\d+)\.(?P<run>\d+)|\.b\d+)?"
    r"_(?P<target>.+)-(?P<target_version>\d+(?:\.\d+)?)-(?P<arch>[A-Za-z0-9_]+)\.tar\.gz$"
)
# Release that holds the tarball; CI passes .../download/pr-<N> for a pull request.
DEFAULT_BASE_URL = "https://github.com/linuzz/logshare_pi/releases/download/latest"
EM_X86_64 = 62
EM_AARCH64 = 183
ET_DYN = 3

SVGS = ("logshare.svg", "logshare_rollover.svg", "logshare_toggled.svg")


def fail(message: str) -> None:
    raise SystemExit(message)


def normalize(name: str) -> str:
    name = name.replace("\\", "/")
    while name.startswith("./"):
        name = name[2:]
    return name


def member(archive: tarfile.TarFile, name: str) -> bytes:
    extracted = archive.extractfile(name)
    if extracted is None:
        fail(f"cannot read {name}")
    return extracted.read()


def text_of(root: ET.Element, tag: str) -> str:
    element = root.find(tag)
    if element is None or element.text is None or not element.text.strip():
        fail(f"metadata.xml lacks <{tag}>")
    return element.text.strip()


def expected_machine(target: str, arch: str) -> int:
    if target == "android-arm64" or arch == "arm64":
        return EM_AARCH64
    return EM_X86_64


def check_elf(data: bytes, machine_expected: int) -> None:
    if len(data) < 20 or data[:4] != b"\x7fELF":
        fail("liblogshare_pi.so is not ELF")
    if data[4] != 2 or data[5] != 1:
        fail("liblogshare_pi.so is not ELF64 little-endian")
    if data[16] != ET_DYN:
        fail("liblogshare_pi.so is not a shared object")
    machine = struct.unpack_from("<H", data, 18)[0]
    if machine != machine_expected:
        fail(f"liblogshare_pi.so has e_machine={machine}, expected {machine_expected}")


def defined_symbols(data: bytes) -> set[str]:
    with tempfile.NamedTemporaryFile(suffix=".so") as temporary:
        temporary.write(data)
        temporary.flush()
        completed = subprocess.run(
            ["nm", "-D", "--defined-only", temporary.name],
            check=False,
            capture_output=True,
            text=True,
        )
        if completed.returncode != 0:
            fail("nm -D failed:\n" + (completed.stderr or completed.stdout))
    names: set[str] = set()
    for line in completed.stdout.splitlines():
        parts = line.split()
        if parts:
            names.add(parts[-1])
    return names


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(
        prog="check_linux_tarball.py",
        usage="%(prog)s [--base-url URL] [--version V] logshare_pi-<version>_<target>-<target-version>-<arch>.tar.gz",
    )
    parser.add_argument("--base-url", default=DEFAULT_BASE_URL, help="release expected in tarball-url")
    parser.add_argument("--version", help="expected version (default: from the file name)")
    parser.add_argument("tarball")
    args = parser.parse_args(argv[1:])
    archive_path = Path(args.tarball)
    match = NAME_RE.match(archive_path.name)
    if match is None:
        fail(
            "name does not follow the Plugin Manager pattern: "
            "logshare_pi-<version>_<target>-<target-version>-<arch>.tar.gz"
        )
    version = match.group("version")
    if match.group("pr"):
        version += f"+pr{match.group('pr')}.{match.group('run')}"
    if args.version:
        version = args.version
    target = match.group("target")
    target_version = match.group("target_version")
    arch = match.group("arch")
    stem = archive_path.name[: -len(".tar.gz")]

    with tarfile.open(archive_path, "r:gz") as archive:
        names = [normalize(name) for name in archive.getnames()]
        metadata_names = [name for name in names if name.endswith("/metadata.xml")]
        if len(metadata_names) != 1:
            fail(f"unexpected metadata.xml: {metadata_names}")
        metadata_name = metadata_names[0]
        top = metadata_name.split("/")[0]
        if top != stem:
            fail(f"root directory {top!r} is not the file name {stem!r}")
        if metadata_name != f"{top}/metadata.xml":
            fail(f"metadata.xml is not at the package root: {metadata_name}")

        library = f"{top}/lib/opencpn/liblogshare_pi.so"
        data_dir = f"{top}/share/opencpn/plugins/logshare_pi/data"
        expected = {
            f"{top}/metadata.xml",
            library,
            *(f"{data_dir}/{svg}" for svg in SVGS),
        }
        missing = sorted(expected - set(names))
        if missing:
            fail("tarball lacks: " + ", ".join(missing) + "\ncontents:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(
                other.startswith(name.rstrip("/") + "/") for other in names
            )

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            fail("entries outside the Plugin Manager layout: " + ", ".join(stray))

        for svg_name in SVGS:
            svg = member(archive, f"{data_dir}/{svg_name}")
            try:
                root = ET.fromstring(svg)
            except ET.ParseError as error:
                fail(f"{svg_name} is not XML: {error}")
            if root.tag != "{http://www.w3.org/2000/svg}svg":
                fail(f"{svg_name} is not an SVG")

        library_bytes = member(archive, library)
        check_elf(library_bytes, expected_machine(target, arch))
        symbols = defined_symbols(library_bytes)
        missing_symbols = sorted({"create_pi", "destroy_pi"} - symbols)
        if missing_symbols:
            fail("liblogshare_pi.so lacks exported symbol: " + ", ".join(missing_symbols))

        payload = member(archive, metadata_name)

    try:
        text = payload.decode("utf-8")
    except UnicodeDecodeError as exc:
        fail(f"metadata.xml is not UTF-8: {exc}")
    if 'encoding="UTF-8"' not in text.split(">", 1)[0]:
        fail('metadata.xml does not declare encoding="UTF-8"')
    if "windows-1252" in text.lower():
        fail("Linux metadata.xml cannot be Windows-1252")
    try:
        root = ET.fromstring(payload)
    except ET.ParseError as exc:
        fail(f"invalid metadata.xml: {exc}")
    if text_of(root, "name") != "LogShare":
        fail("metadata.xml: <name> is not LogShare")
    if text_of(root, "version") != version:
        fail(f"metadata.xml: <version> {text_of(root, 'version')!r} is not {version}")
    if text_of(root, "target") != target:
        fail(f"metadata.xml: <target> {text_of(root, 'target')!r} is not {target}")
    if text_of(root, "target-version") != target_version:
        fail(
            "metadata.xml: <target-version> "
            f"{text_of(root, 'target-version')!r} is not {target_version}"
        )
    if text_of(root, "target-arch") != arch:
        fail(f"metadata.xml: <target-arch> {text_of(root, 'target-arch')!r} is not {arch}")
    if text_of(root, "api-version") != "1.18":
        fail("metadata.xml: <api-version> is not 1.18")
    expected_url = args.base_url.rstrip("/") + "/" + archive_path.name
    if text_of(root, "tarball-url") != expected_url:
        fail("tarball-url does not point at " + expected_url)
    if "opencpn.log" not in text_of(root, "summary"):
        fail("metadata.xml: <summary> lost its text")

    kind = "android" if target == "android-arm64" else "linux"
    print(f"tarball {kind} ok:", archive_path.name)
    for name in sorted(expected):
        print(" ", name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
