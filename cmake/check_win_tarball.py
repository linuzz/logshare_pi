#!/usr/bin/env python3
"""Check the Plugin Manager tarball layout and Windows-1252 metadata."""

from __future__ import annotations

import argparse
import re
import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from write_win_metadata import DEFAULT_BASE_URL, to_windows_1252  # noqa: E402

# logshare_pi-<X.Y.Z>[.pr<N>.<run> | .b<run>]_msvc-wx32-10-x86.tar.gz
NAME_RE = re.compile(r"^logshare_pi-(\d+\.\d+\.\d+)(?:\.pr(\d+)\.(\d+)|\.b\d+)?_msvc-wx32-10-x86\.tar\.gz$")

SVGS = ("logshare.svg", "logshare_rollover.svg", "logshare_toggled.svg")


def expected_version(name: str) -> str:
    match = NAME_RE.match(name)
    if match is None:
        raise SystemExit("name does not follow the pattern: logshare_pi-<version>[.pr<N>.<run>|.b<run>]_msvc-wx32-10-x86.tar.gz")
    if match.group(2):
        return f"{match.group(1)}+pr{match.group(2)}.{match.group(3)}"
    return match.group(1)


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(prog="check_win_tarball.py")
    parser.add_argument("--base-url", default=DEFAULT_BASE_URL, help="release expected in tarball-url")
    parser.add_argument("--version", help="expected version (default: from the file name)")
    parser.add_argument("tarball")
    args = parser.parse_args(argv[1:])
    archive_path = Path(args.tarball)
    version = args.version or expected_version(archive_path.name)
    with tarfile.open(archive_path, "r:gz") as archive:
        names = [name.replace("\\", "/") for name in archive.getnames()]
        metadata_names = [name for name in names if name.endswith("/metadata.xml")]
        if len(metadata_names) != 1:
            raise SystemExit(f"unexpected metadata.xml: {metadata_names}")
        metadata_name = metadata_names[0]
        top = metadata_name.split("/")[0]
        expected = {
            f"{top}/metadata.xml",
            f"{top}/plugins/logshare_pi.dll",
            *(f"{top}/plugins/logshare_pi/data/{svg}" for svg in SVGS),
        }
        missing = sorted(expected - set(names))
        if missing:
            raise SystemExit("tarball lacks: " + ", ".join(missing) + "\ncontents:\n" + "\n".join(names))

        def is_directory(name: str) -> bool:
            return name.endswith("/") or any(other.startswith(name.rstrip("/") + "/") for other in names)

        stray = [name for name in names if name not in expected and not is_directory(name)]
        if stray:
            raise SystemExit("entries outside the Plugin Manager layout: " + ", ".join(stray))
        def member(name: str) -> bytes:
            extracted_member = archive.extractfile(name)
            if extracted_member is None:
                raise SystemExit(f"cannot read {name}")
            return extracted_member.read()

        for svg_name in SVGS:
            svg = member(f"{top}/plugins/logshare_pi/data/{svg_name}")
            if b"<svg" not in svg or b"</svg>" not in svg:
                raise SystemExit(f"{svg_name} is not an SVG")

        extracted = archive.extractfile(metadata_name)
        if extracted is None:
            raise SystemExit("cannot read metadata.xml")
        payload = extracted.read()
    # The packaged file is Windows-1252. Re-encoding the same text must match.
    text = payload.decode("cp1252")
    if to_windows_1252(text.replace('encoding="windows-1252"', 'encoding="UTF-8"', 1), args.base_url) != payload:
        raise SystemExit("tarball metadata.xml is not stable Windows-1252")
    expected_url = args.base_url.rstrip("/") + "/" + archive_path.name
    if f"<tarball-url>{expected_url}</tarball-url>" not in text:
        raise SystemExit("tarball-url does not point at " + expected_url)
    if f"<version>{version}</version>" not in text:
        raise SystemExit(f"metadata.xml: <version> is not {version}")
    print("tarball ok:", archive_path.name)
    for name in sorted(expected):
        print(" ", name)
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
