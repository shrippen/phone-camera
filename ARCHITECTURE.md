# Architecture

How this repository is meant to be built. Where the code differs today is listed under
"Known deviations". Change this file in the PR that changes the structure.

## What it does

The phone's camera for a Qt app, as a static library with the QML module `PhoneCamera`: a page
gets a live picture and photos, and an app can build a camera of its own kind from the same
parts. Apps take it in as a Git submodule; it knows none of them.

## Building blocks

For an app, in `include/`:

| Path | Its one task |
|---|---|
| `live_camera.h` | The page's camera: the main back camera's picture, upright, and photos. A QML element. |
| `camera_flow.h` | When a camera is open: asks for the permission, lets go while the app is out of sight, takes it back, starts anew after a loss. Knows no camera; its owner opens and closes. |
| `camera_stream.h` | Android: one camera of the system that sends pictures and photos, with a request its user writes. |
| `android_camera.h` | Android: reads what a camera can, writes an exposure into a request. |
| `permission.h` | Asks the person for a permission, on Android also where Qt shows no question. |
| `camera_app.h` | What the system says of the app: in front or away; keeps the screen on. |
| `screen.h` | What the screen asks of a picture: how many rows, how far turned. |
| `picture_size.h`, `sensor_light.h` | Rules an app needs too: which size is asked for; a fixed exposure as time and gain. |

Inside, in `src/`; an app does not see them:

| Path | Its one task |
|---|---|
| `photo_camera.h`, `photo_camera_android.cpp`, `photo_camera_qt.cpp` | The main back camera behind one face: camera2 on Android, Qt Multimedia elsewhere. |
| `camera_hold.h` | The rule when a camera runs and what follows a loss. |
| `picture_limit.h` | Counts how many pictures are out at once. |
| `camera_thread.h` | Hands orders to the system's camera one after the other, off the page's thread. |
| `lent_picture.h` | Shows a picture from the camera's own memory, without a copy. |
| `picture_layout.h` | How a phone laid a picture's colours out, and a copy of it. |
| `*.cpp` beside a header of `src/` | That header's code. |
| `picture_turn.h`, `question_turn.h` | The turn of a picture as arithmetic; when Android's question is over. |
| `*.cpp` beside a header of `include/` | That header's code. |

`tests/` holds one test per block of row 1, and for CameraFlow and LiveCamera;
`CMakeLists.txt` chooses the files of a system and runs the tests with every desktop build of
the library itself.

## Layers

    an app: a QML page, or a camera of its own kind in C++     sees include/ only
    ─────────────────────────────────────────────────────────────────────────────
    4 page     LiveCamera
    3 camera   CameraFlow (when it is open)      PhotoCamera (the main back one)
    2 system   Permission   CameraApp   Screen   CameraStream   AndroidCamera
               └─ Qt, JNI ───────────────────┘   └─ camera2 ─────────────────┘
    1 rules    CameraHold  PictureLimit  PictureTurn  QuestionTurn  PictureSize
               SensorLight  PictureLayout  LentPicture  CameraThread

- A block uses blocks in any row below its own, not only the next, never one in its own row or
  above (owner, 20.12.2026; deviates from "only the layer directly below" in `RULES.md`).
- An app enters at any row, through `include/` only. A header moves there only when an app
  needs it; a PR names what a change in `include/` breaks for the apps.
- A header in `include/` names nothing of `src/`, not even for a test.
- Nothing in here knows an app: no texts, no folders, no names of an app's pages. Faults leave
  as an enum.
- Only row 2 talks to the system (camera2, JNI, `QCamera`, `QMediaDevices`, `QImageCapture`,
  `QMediaCaptureSession`), and `photo_camera_qt.cpp`, which is the desktop's camera. Qt's
  picture types (`QVideoFrame`, `QVideoSink`) may be used in every row.
- Row 1 needs no device: plain numbers or plain Qt. A decision that can be made without a
  phone lives there, with a test, not in a file only Android builds.
- A difference between systems is two files (`_android`, `_qt`) chosen by CMake, never a
  switch inside one file.
- CameraFlow and the cameras do not know each other: the flow gets its camera as steps of its
  owner, a camera sends through what the flow hands it. What a camera sends on its own threads
  reaches a page only that way.
- On Android, opening, closing, changing and shooting go through CameraThread; the page's thread
  never waits for camera2. On the desktop the page's thread opens, closes and shoots through Qt's
  camera directly.

## Where new things go

| Change | Touch |
|---|---|
| A property or signal of the page's camera | `include/live_camera.h`, `src/live_camera.cpp`, `tests/live_camera_test.cpp`, `README.md` |
| When a camera opens, lets go or starts anew | the rule in `src/camera_hold.h` with its test; then `src/camera_flow.cpp`, `tests/camera_flow_test.cpp` |
| Something read from or asked of camera2 | `include/android_camera.h`, `src/android_camera.cpp`; a phone |
| How the stream opens, repeats, shoots | `src/camera_stream.cpp`; what needs no device into a row 1 file with a test; a phone |
| A calculation without a device | a header of its own in `src/`, `tests/<name>_test.cpp`, a `camera_test` line in `CMakeLists.txt` |
| A permission of another kind | `permissionNames` in `include/permission.h` |
| A difference between Android and the rest | a pair `<name>_android.cpp`, `<name>_qt.cpp` behind one header, both in `CMakeLists.txt` |
| A header an app now needs | move it from `src/` to `include/`, `CMakeLists.txt`, the table above, `README.md` |
| What only one app needs (a text, its metering, its choice of lens) | not here: the app |

## Known deviations

- `permission.h` and `permission.cpp` choose Android by `#ifdef Q_OS_ANDROID` inside one file,
  not by two files. Owner, 20.12.2026: split it later.
- `camera_hold.h` (row 1) takes the type `Place` from `camera_app.h` (row 2), whose Android file
  in turn uses `camera_hold.h`. Owner, 20.12.2026: untangle it later.
- `include/live_camera.h` names `PhotoCamera` of `src/` in a second constructor, for the tests;
  `include/camera_flow.h` and `include/camera_stream.h` name inner headers in comments. Owner,
  20.12.2026: not wanted, change it later.
