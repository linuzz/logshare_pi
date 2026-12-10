# Changelog

All notable changes to this project are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[Semantic Versioning](https://semver.org/).

## [Unreleased]

### Changed
- The plugin catalog moved to the shared repo
  [opencpn-plugin-catalog](https://github.com/linuzz/opencpn-plugin-catalog).
  New URL:
  `https://github.com/linuzz/opencpn-plugin-catalog/releases/download/catalog/ocpn-plugins.xml`.
  CI sends a `repository_dispatch` to it after each release.

### Removed
- The own catalog: the `catalog` job and release, `ci/make_catalog.py` and its
  test. A `pr-cleanup` job still deletes `pr-<N>` pre-releases of closed PRs.

## [0.1.0] - 2026-12-09

### Added
- Toolbar button in the NavTools icon style (OpenCPN API 1.18).
- Android: a chooser (whole log, "lop touch:" lines, "navtools touch" lines,
  previous run) opens the share sheet with that log. The last choice is saved;
  Cancel closes it without sharing.
- Android: the shared copy goes to `Download/logshare/` through MediaStore,
  named by choice and time (`opencpn-log_<choice>_<YYYY-MM-DD_HHMMSS>.txt`),
  replacing the earlier copies; if that fails, the log's last 100 KB go as text.
- The previous run's log is kept by the plugin, whatever its size and after a
  crash (`logshare/previous.log`).
- Windows and Linux: the button opens the folder that holds the log.
- Builds for Android arm64, Windows Win32, Ubuntu 24.04 and Flatpak, with
  releases and an own plugin catalog.
