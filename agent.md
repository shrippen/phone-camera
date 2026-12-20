# Working rules for this repository

The rules for all shrippen repositories are in `RULES.md`, a synced copy; do not edit it here.
This file holds only what is particular to this repository.

## Purpose

The phone's camera for any Qt app (`README.md`). Made for Klappe Companion and Mitori's
QR page. An app takes it in as a Git submodule at a commit; a change reaches it only when the app
raises that. Until Companion does, it builds its own copy (`camera/` there): a fix goes to both.

## Limits

- Knows no app: no texts, no folders, no names of an app's pages.
- One file per system (`_android`, `_qt`), chosen by CMake. A `#ifdef Q_OS_ANDROID` before the first
  Qt header once built the desktop half for Android without a word.
- Public names (`LiveCamera`, `CameraStream`, their properties and signals) are used by the apps:
  name in the PR what breaks.

## Checks

- Desktop, with all tests: `cmake -S . -B build -G Ninja && cmake --build build`.
- Android: CI builds nothing for it. Build it with an app and look at it on a phone when a file
  `*_android.cpp`, `android_camera.*`, `camera_stream.*` or `permission.*` changes; say so in the PR.
- `pipx run tools/structure-check.py`.

## Repository (this project)

- CI runs on the GitHub mirror (`.github/workflows/ci.yml`) and reports to Gitea as the commit
  status `github / test`. The merge waits for it.
- Temporary files: `~/.cache/claude/phone-camera/`.
