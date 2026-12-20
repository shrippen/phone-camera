#include "screen.h"

#include "picture_turn.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace PhoneCamera {

namespace Screen {

int rows()
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    const QSize size = screen->size();

    return qRound(std::min(size.width(), size.height()) * screen->devicePixelRatio());
}

int upright(int sensor)
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) {
        return sensor;
    }
    return PictureTurn::upright(sensor, screen->nativeOrientation(), screen->orientation());
}

} // namespace Screen

} // namespace PhoneCamera
