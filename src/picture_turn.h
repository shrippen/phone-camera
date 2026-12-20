#pragma once

#include <Qt>

namespace PhoneCamera {

// How far a camera's picture is turned clockwise so it stands upright on the screen, however the
// phone is held. Plain arithmetic without a device, so it is tested.
//
//   sensor turned 90° in the phone:   upright 90   on its left side 0   head down 270   right 180
namespace PictureTurn {

constexpr int kQuarter = 90;
constexpr int kFull = 360;

// Quarters the screen's content is turned against the phone's edge.
constexpr int quarters(Qt::ScreenOrientation orientation)
{
    switch (orientation) {
    case Qt::LandscapeOrientation:
        return 1;
    case Qt::InvertedPortraitOrientation:
        return 2;
    case Qt::InvertedLandscapeOrientation:
        return 3;
    default:
        return 0;
    }
}

// `sensor`: the degrees the camera says its picture is turned in the phone; `native`: how the
// phone's screen lies by itself, `now`: how it is held.
constexpr int upright(int sensor, Qt::ScreenOrientation native, Qt::ScreenOrientation now)
{
    const int held = (quarters(now) - quarters(native)) * kQuarter;

    return (sensor - held + kFull) % kFull;
}

} // namespace PictureTurn

} // namespace PhoneCamera
