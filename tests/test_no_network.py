#!/usr/bin/env python3
"""The plugin has no network code: the log leaves only through the share sheet."""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCES = ("*.h", "*.cpp", "*.inc")
FORBIDDEN = re.compile(
    r"\b(socket|getaddrinfo|gethostbyname|curl_\w+|wxSocket\w*|wxURL|wxHTTP|wxFTP|wxProtocol"
    r"|QNetwork\w*|QTcp\w*|QUdp\w*|HttpURLConnection|URLConnection|OkHttp)\b"
    r"|https?://|<curl/|<sys/socket\.h>|<netdb\.h>|java/net/",
    re.IGNORECASE,
)


def offending_lines(text: str) -> list[tuple[int, str]]:
    return [(n, line.strip()) for n, line in enumerate(text.splitlines(), 1) if FORBIDDEN.search(line)]


def main() -> int:
    bad = []
    files = sorted(p for pattern in SOURCES for p in (ROOT / "src").rglob(pattern))
    if not files:
        print("no sources found in src/", file=sys.stderr)
        return 1
    for path in files:
        for number, line in offending_lines(path.read_text(encoding="utf-8")):
            bad.append(f"{path.relative_to(ROOT)}:{number}: {line}")
    if bad:
        print("network code is not allowed in src/:", file=sys.stderr)
        print("\n".join(bad), file=sys.stderr)
        return 1
    for sample in ('#include <sys/socket.h>', 'curl_easy_init();', 'auto url = "https://x";', "QNetworkAccessManager m;"):
        if not offending_lines(sample):
            print(f"the check misses: {sample}", file=sys.stderr)
            return 1
    print(f"no network code: {len(files)} files in src/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
