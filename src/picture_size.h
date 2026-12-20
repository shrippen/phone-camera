#pragma once

#include <QSize>
#include <vector>

namespace PhoneCamera {

// How far off Qt's rounding of the screen's size puts its rows: 1080 at 2.75 read 1081.
constexpr int kRowsRounded = 2;

// The smallest of `sizes` at least `rows` high, so each pixel of the screen gets one of the
// camera; the largest if none is. Invalid without sizes.
inline QSize sizeFor(const std::vector<QSize> &sizes, int rows)
{
    QSize best;
    for (const QSize &size : sizes) {
        const bool enough = size.height() >= rows - kRowsRounded;
        const bool bestEnough = best.height() >= rows - kRowsRounded;
        const bool better = enough && bestEnough ? size.height() < best.height() : size.height() > best.height();
        if (!best.isValid() || better) {
            best = size;
        }
    }

    return best;
}

} // namespace PhoneCamera
