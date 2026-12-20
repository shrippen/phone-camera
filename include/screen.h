#pragma once

namespace PhoneCamera {

// What the screen asks of a camera's picture.
namespace Screen {

// The pixels of the screen's short side: the height of a picture that fills it, turned either way.
int rows();

// The degrees the sensor's picture is turned for the person, as the screen stands now.
int upright(int sensor);

} // namespace Screen

} // namespace PhoneCamera
