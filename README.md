# PhoneCamera

The phone's camera for a Qt app, as a static library with the QML module `PhoneCamera`. It knows
nothing of the app that uses it. On Android it talks to camera2 itself; elsewhere it goes through
Qt Multimedia.

## A page with a camera

```qml
import QtMultimedia
import PhoneCamera

VideoOutput { id: output }
LiveCamera {
    id: camera
    active: page.visible
    videoSink: output.videoSink
    onPhotoTaken: jpeg => page.keep(jpeg)
}
Button { enabled: camera.ready && !camera.photoWaiting; onClicked: camera.takePhoto() }
Label { visible: camera.error === LiveCamera.Denied; text: qsTr("The camera is not allowed.") }
```

`LiveCamera` asks for the permission and shows the picture upright. On Android it lets go of the
camera while the app is out of sight and takes it back after; elsewhere the app sets `active`. Who reads the pictures (a QR code) connects to the
sink's `videoFrameChanged`. Errors are an enum; the texts are the app's.

## Taking it in

As a Git submodule, with Qt 6.10 or later. The relative address is for the apps beside this
repository; others take `https://github.com/shrippen/phone-camera.git`. The path in CMake is that
of an app whose `CMakeLists.txt` lies in a folder of its own (`app/`):

```sh
git submodule add ../phone-camera.git third_party/phone-camera
```

```cmake
add_subdirectory(../third_party/phone-camera ${CMAKE_BINARY_DIR}/phone-camera)
target_link_libraries(app PRIVATE phone_cameraplugin)   # phone_camera from C++ only
```

An app that turns Qt's import scan off names the plugin itself: `Q_IMPORT_QML_PLUGIN(PhoneCameraPlugin)`.

Android: API 28 or later (tried on Android 13), and in the manifest

```xml
<uses-permission android:name="android.permission.CAMERA"/>
<uses-feature android:name="android.hardware.camera" android:required="false"/>
```

## Parts

For an app, in `include/`:

| File | Its one task |
|---|---|
| `live_camera.h` | The camera of a page (above). |
| `camera_flow.h` | Asks, opens, lets go and starts anew, for `LiveCamera` and for an app's camera of its own kind. |
| `camera_stream.h` | Android: any camera with a request of the app's own (exposure, zoom, tone curve). |
| `android_camera.h`, `sensor_light.h` | Reading what a camera can; a fixed exposure as time and gain. |
| `picture_size.h`, `screen.h` | Which size is asked for, and how far a picture is turned for the person. |
| `permission.h` | Android's question, also where Qt shows none. |
| `camera_app.h` | Where the system says the app is; keeps the screen on. |

Inside, in `src/`; an app does not see them:

| File | Its one task |
|---|---|
| `photo_camera.h` | Pictures and photos of the main back camera; one file per kind (`_android`, `_qt`). |
| `camera_hold.h` | The rule when the camera runs. |
| `camera_thread.h` | Hands orders to the system one after the other, so no page waits. |
| `lent_picture.h` | Shows a picture from the camera's own memory, without a copy. |
| `picture_layout.h` | Android: how the camera laid a picture out, and a copy of it. |
| `picture_limit.h` | How many pictures are out at once. |
| `picture_turn.h`, `question_turn.h` | The turn as plain arithmetic; when Android's question is over. |

Building it on the desktop runs its tests: `cmake -S . -B build && cmake --build build`.

The repository lives on a private Gitea; GitHub is its public mirror. License: MIT.
