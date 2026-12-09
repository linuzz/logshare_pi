#!/usr/bin/env python3
"""Desktop action: one wxLaunchDefaultApplication call, the path as fallback.

The call itself needs a desktop session, so this checks the code's shape:
the folder opens with wxLaunchDefaultApplication (Explorer, xdg-open, or
the Flatpak OpenURI portal), a failure shows the path, and Android keeps
the share sheet instead.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def main() -> int:
    source = (ROOT / "src" / "open_folder.cpp").read_text(encoding="utf-8")
    plugin = (ROOT / "src" / "logshare_pi.cpp").read_text(encoding="utf-8")
    bad = []
    if source.count("wxLaunchDefaultApplication(dir)") != 1:
        bad.append("open_folder.cpp: expected one wxLaunchDefaultApplication(dir) call")
    if not re.search(r"if \(!dir\.empty\(\) && wxLaunchDefaultApplication\(dir\)\) \{\s*.*\s*return true;", source):
        bad.append("open_folder.cpp: success must return true before the fallback")
    if "OCPNMessageBox_PlugIn(" not in source or '"\\n" + dir' not in source:
        bad.append("open_folder.cpp: the fallback must show the path")
    if re.search(r"\b(system|wxExecute|ShellExecute\w*)\s*\(", source):
        bad.append("open_folder.cpp: only wxLaunchDefaultApplication may open the folder")
    callback = re.search(r"void logshare_pi::OnToolbarToolCallback\(int\) \{(.*?)\n\}", plugin, re.S)
    if not callback:
        bad.append("logshare_pi.cpp: OnToolbarToolCallback not found")
    else:
        body = callback.group(1)
        android, _, desktop = body.partition("#else")
        if "#ifdef __OCPN__ANDROID__" not in android or "OpenLogFolder(" not in desktop:
            bad.append("logshare_pi.cpp: the desktop branch must call OpenLogFolder, Android must not")
        if "OpenLogFolder(" in android:
            bad.append("logshare_pi.cpp: Android must not open a folder")
    if bad:
        print("\n".join(bad), file=sys.stderr)
        return 1
    print("open folder ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
