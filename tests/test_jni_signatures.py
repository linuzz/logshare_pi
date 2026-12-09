#!/usr/bin/env python3
"""Every JNI descriptor in src/android_share.cpp is well formed.

The JNI calls only run on a phone, and a typo in a descriptor fails there
at run time. This checks each method descriptor "(...)R" and each field
type "L...;" literal, and that class names use '/' and not '.'.
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = ROOT / "src" / "android_share.cpp"
TYPE = r"(?:\[*(?:[ZBCSIJFD]|L[A-Za-z_$][\w$]*(?:/[A-Za-z_$][\w$]*)*;))"
METHOD = re.compile(rf"^\(({TYPE})*\)(?:V|{TYPE})$")
FIELD = re.compile(rf"^{TYPE}$")
CLASS = re.compile(r"^[a-z]+(?:/[A-Za-z_$][\w$]*)+$")


def main() -> int:
    text = SOURCE.read_text(encoding="utf-8")
    text = re.sub(r"//[^\n]*", "", text)  # comments may quote text like "(1)"
    literals = re.findall(r'"((?:[^"\\]|\\.)*)"', text)
    bad = []
    methods = [s for s in literals if s.startswith("(")]
    fields = [s for s in literals if re.match(r"^\[*L[\w/$]+;$", s)]
    classes = [s for s in literals if re.match(r"^(android|java)/", s)]
    for item in methods:
        if not METHOD.match(item):
            bad.append(f"bad method descriptor: {item}")
    for item in fields:
        if not FIELD.match(item):
            bad.append(f"bad field type: {item}")
    for item in classes:
        if not CLASS.match(item):
            bad.append(f"bad class name: {item}")
    if any("." in s for s in methods + fields):
        bad.append("descriptors must use '/' in class names")
    if len(methods) < 10 or not classes:
        bad.append(f"expected the JNI calls in {SOURCE.name}; found {len(methods)} descriptors")
    for sample, ok in (("(Ljava/lang/String;)V", True), ("(Ljava.lang.String;)V", False), ("(I)", False),
                       ("([BII)V", True)):
        if bool(METHOD.match(sample)) != ok:
            bad.append(f"the check is wrong for {sample}")
    if bad:
        print("\n".join(bad), file=sys.stderr)
        return 1
    print(f"jni ok: {len(methods)} method descriptors, {len(classes)} classes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
