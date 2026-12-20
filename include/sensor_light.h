#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace PhoneCamera {

// How a camera's sensor gets a fixed amount of light: so long open, at so much gain. Plain numbers,
// no device, so it is tested (tests/sensor_light_test.cpp).
struct SensorLight {
    // Whole half-waves of mains light (50 Hz), so lamps do not flicker through the picture.
    static constexpr std::array TimesMs = {40.0, 20.0, 10.0};

    std::int64_t timeMin = 0;
    std::int64_t timeMax = 0;
    std::int32_t isoMin = 0;
    std::int32_t isoMax = 0;

    struct Split {
        std::int64_t ns = 0;
        std::int32_t iso = 0;

        double light() const { return ns / 1e6 * iso; }
    };

    // `light` in ms times ISO: the longest time the least gain allows, within what the sensor can.
    Split split(double light) const
    {
        double ms = light / isoMin;
        for (const double time : TimesMs) {
            if (light / time >= isoMin) {
                ms = time;
                break;
            }
        }
        const std::int64_t ns = std::clamp(std::int64_t(ms * 1e6), timeMin, timeMax);
        return {ns, std::clamp(std::int32_t(std::lround(light / (ns / 1e6))), isoMin, isoMax)};
    }
};

} // namespace PhoneCamera
