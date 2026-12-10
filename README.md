# LogShare (logshare_pi)

An OpenCPN plugin that sends `opencpn.log` off an Android phone in a few taps,
through Android's share sheet: e-mail, Drive, WhatsApp or any app you pick.

## Use

**Android** (OpenCPN 5.14, arm64): tap the share icon on the toolbar. A small
chooser opens:

- **Whole log**: the log of this run.
- **Only "lop touch:" lines** and **Only "navtools touch" lines**: just one
  plugin's lines (a line matches if it contains the text anywhere).
- **Previous run - <date>**: the log of the run before, kept by the plugin
  whatever its size, even after a crash. Before the first full run it reads
  "none kept".

One tap on an option opens the share sheet; pick the app. That is three taps
from the chart. The last option you used is highlighted next time. **Cancel**
at the bottom closes the chooser without sharing.

The plugin writes the shared copy to `Download/logshare/`, named by choice and
time, e.g. `opencpn-log_lop-touch_2026-12-09_134512.txt` (a previous run gets
the time its log was last written). Each share deletes the plugin's earlier
copies there. If that copy cannot be made, the share sheet gets
the end of the log as text instead (at most 100 KB, first line
"truncated, N lines omitted").

**Windows and Linux**: the button opens the folder that holds `opencpn.log`.
The `logshare/` folder next to it holds `current.log` and `previous.log`.

## Install

LogShare is in the shared catalog
[opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog),
with the other plugins of linuzz. In OpenCPN: **Options → Plugins →
Settings...**, choose **custom** under **Select plugin catalog**, paste

    https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml

tap **Done** and **Update Plugin Catalog: custom**, then install **LogShare**
and enable it. On Windows, **Settings...** needs `CatalogExpert=1` under
`[PlugIns]` in `C:\ProgramData\opencpn\opencpn.ini`. The old URL
(`.../logshare_pi/releases/download/catalog/...`) is gone: replace it with the
new one on each device. Tarballs for each target are also on
the [latest release](https://github.com/linuzz/logshare_pi/releases/tag/latest),
for **Options → Plugins → Import plugin**.

Targets: Android arm64 (OpenCPN 5.14), Windows Win32 (OpenCPN 5.12.4),
Ubuntu 24.04 and Flatpak (`org.freedesktop.Platform` 25.08).

## Privacy

The log can hold positions, routes and device details. The plugin has no
network code (a test in CI checks this) and no built-in recipient: the log
goes only where you send it from the share sheet.

## How the previous run is kept

OpenCPN on Android deletes `opencpn.log` at every start, and keeps
`opencpn.log.log` only when the old log was over 1 MB. So at start the plugin
renames its own `logshare/current.log` to `previous.log` and hard-links the new
`opencpn.log` to `current.log`; a crashed run keeps every line. If the storage
refuses hard links, the plugin copies new lines every second instead (a crash
can then lose up to the last second). The OpenCPN log says which:
`logshare: keep=link` or `logshare: keep=mirror`.

## Build

    cmake -S . -B build
    cmake --build build --config Release --target package_plugin

Windows needs `-A Win32` and wxWidgets 3.2 (vc14x); Android needs
`-DCMAKE_TOOLCHAIN_FILE=cmake/android-aarch64-toolchain.cmake` and
`-DLOGSHARE_ANDROID_COMMON=<OCPNAndroidCommon>` (see `ci/build-android-arm64.sh`).

## Test

    ctest --test-dir build --output-on-failure

The C++ core tests (`tests/test_log_*.cpp`, `tests/test_share_choice.cpp`) and
the Python tests (`tests/test_*.py`) run in CI on every pull request. The
Python tests also run alone: `python tests/test_icon.py`.

## License

GPL-2.0, see [LICENSE](LICENSE).
