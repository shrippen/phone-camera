#pragma once

#include "camera_hold.h"

namespace PhoneCamera {

// What the system knows of the app that uses a camera.
namespace CameraApp {

// Where the app is now (ActivityManager.RunningAppProcessInfo); always in front off Android.
CameraHold::Place place();

// The screen stays on while nobody touches the phone. Android only.
enum class Display { StaysOn, GoesDark };
void keep(Display display);

} // namespace CameraApp

} // namespace PhoneCamera
