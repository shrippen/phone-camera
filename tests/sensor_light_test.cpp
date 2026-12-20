// An amount of light as time and gain of the sensor (include/sensor_light.h). Runs with the build: a
// failure fails it.
#include "sensor_light.h"

#include <cmath>
#include <cstdio>

using PhoneCamera::SensorLight;

namespace {

// The Pixel 4's main camera.
constexpr SensorLight kSensor{13600, 1000000000, 55, 7111};

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL sensor_light: %s\n", what);
        failures++;
    }
}

bool near(double a, double b)
{
    return std::abs(a - b) < 0.01;
}

// The time follows the mains' light, the gain does the rest.
void timeAndGain()
{
    const auto dark = kSensor.split(40 * 200);
    check(dark.ns == 40000000 && dark.iso == 200, "40 ms while the gain allows it");
    const auto room = kSensor.split(2000);
    check(room.ns == 20000000 && room.iso == 100, "20 ms");
    const auto lit = kSensor.split(1000);
    check(lit.ns == 10000000 && lit.iso == 100, "10 ms");
    check(kSensor.split(1009).iso == 101, "the gain is rounded");
    const auto sun = kSensor.split(55);
    check(sun.ns == 1000000 && sun.iso == 55, "shorter only at the least gain");
}

void withinTheSensor()
{
    check(near(kSensor.split(1e9).light(), 40.0 * 7111), "no more than it can");
    const auto least = kSensor.split(1e-6);
    check(least.ns == 13600 && least.iso == 55, "no less either");
}

// Stops down and up again are back where they were.
void thereAndBack()
{
    const double light = kSensor.split(8000).light();
    const double dark = kSensor.split(light * std::exp2(-2)).light();
    check(near(kSensor.split(dark * std::exp2(2)).light(), light), "the same light");
}

} // namespace

int main()
{
    timeAndGain();
    withinTheSensor();
    thereAndBack();

    return failures == 0 ? 0 : 1;
}
