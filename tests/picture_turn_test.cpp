// The Sucher's picture stood on its head with the phone on its side (15.12.2026).
#include "picture_turn.h"

#include <cstdio>

using namespace PhoneCamera;

namespace {

int failed = 0;

void check(int got, int wanted, const char *what)
{
    if (got != wanted) {
        std::fprintf(stderr, "FAILED: %s: %d, not %d\n", what, got, wanted);
        ++failed;
    }
}

} // namespace

int main()
{
    constexpr int kSensor = 90;
    const auto turn = [](Qt::ScreenOrientation now) {
        return PictureTurn::upright(kSensor, Qt::PortraitOrientation, now);
    };
    check(turn(Qt::PortraitOrientation), 90, "upright");
    check(turn(Qt::LandscapeOrientation), 0, "on its left side");
    check(turn(Qt::InvertedPortraitOrientation), 270, "head down");
    check(turn(Qt::InvertedLandscapeOrientation), 180, "on its right side");

    // A tablet whose screen lies on its side by itself, its sensor with it.
    check(PictureTurn::upright(0, Qt::LandscapeOrientation, Qt::LandscapeOrientation), 0, "a tablet as it lies");
    check(PictureTurn::upright(0, Qt::LandscapeOrientation, Qt::PortraitOrientation), 90, "a tablet upright");

    return failed;
}
