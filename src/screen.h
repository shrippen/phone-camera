#pragma once

#include "picture_turn.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace PhoneCamera {

// What the screen asks of a camera's picture.
namespace Screen {

// The pixels of the screen's short side: the height of a picture that fills it, turned either way.
inline int rows()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    const QSize size = screen->size();

    return qRound(std::min(size.width(), size.height()) * screen->devicePixelRatio());
}

// The degrees the sensor's picture is turned for the person, as the screen stands now.
inline int upright(int sensor)
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) {
        return sensor;
    }
    return PictureTurn::upright(sensor, screen->nativeOrientation(), screen->orientation());
}

} // namespace Screen

} // namespace PhoneCamera
