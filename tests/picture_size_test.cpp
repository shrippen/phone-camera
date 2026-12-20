// Which of a camera's sizes is asked for (include/picture_size.h). Runs with the build: a failure fails it.
#include "picture_size.h"

#include <cstdio>

using PhoneCamera::sizeFor;

namespace {

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL picture_size: %s\n", what);
        failures++;
    }
}

void testSize()
{
    const std::vector<QSize> sizes{{4032, 3024}, {1440, 1080}, {640, 480}, {1920, 1440}, {1280, 960}};
    check(sizeFor(sizes, 1080) == QSize(1440, 1080), "one to one with the screen");
    check(sizeFor(sizes, qRound(393 * 2.75)) == QSize(1440, 1080), "the Pixel 4's rows, rounded by Qt");
    check(sizeFor(sizes, qRound(309 * 3.5)) == QSize(1440, 1080), "and those of a denser screen");
    check(sizeFor(sizes, 1000) == QSize(1440, 1080), "never below the screen");
    check(sizeFor(sizes, 9999) == QSize(4032, 3024), "the largest when none is enough");
    check(!sizeFor({}, 1080).isValid(), "none without sizes");
}

} // namespace

int main()
{
    testSize();

    return failures == 0 ? 0 : 1;
}
