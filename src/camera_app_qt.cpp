#include "camera_app.h"

namespace PhoneCamera::CameraApp {

CameraHold::Place place()
{
    return CameraHold::Place::Front;
}

void keep(Display) { }

} // namespace PhoneCamera::CameraApp
