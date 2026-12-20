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

```cmake
add_subdirectory(camera ${CMAKE_BINARY_DIR}/camera)
target_link_libraries(app PRIVATE phone_cameraplugin)   # phone_camera from C++ only
```

Android: API 29 or later, and in the manifest

```xml
<uses-permission android:name="android.permission.CAMERA"/>
<uses-feature android:name="android.hardware.camera" android:required="false"/>
```

## Parts

| File | Its one task |
|---|---|
| `live_camera.h` | The camera of a page (above). |
| `photo_camera.h` | Pictures and photos of the main back camera; one file per kind (`_android`, `_qt`). |
| `camera_stream.h` | Android: any camera with a request of the app's own (exposure, zoom, tone curve). |
| `camera_thread.h` | Hands orders to the system one after the other, so no page waits. |
| `lent_picture.h` | Shows a picture from the camera's own memory, without a copy. |
| `android_camera.h`, `sensor_light.h` | Reading what a camera can; a fixed exposure as time and gain. |
| `camera_hold.h`, `camera_app.h` | When the camera runs, from where the system says the app is; one file per kind like `photo_camera.h`. |
| `permission.h`, `question_turn.h` | Android's question, also where Qt shows none. |
| `picture_size.h`, `picture_turn.h`, `screen.h` | Which size, and how far it is turned. |

Building it on the desktop runs its tests: `cmake -S camera -B build && cmake --build build`.
