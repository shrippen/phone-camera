#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

namespace PhoneCamera {

// How a camera's sensor gets a fixed amount of light: so long open, at so much gain. Plain numbers,
// no device, so it is tested (tests/meter_flow_test.cpp).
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

// What the automatic exposure chooses, without the stops it was moved. While it is on its way to a
// new choice a picture's light and the stops asked for do not belong together, so only a picture
// it has settled on counts; until the first of those, any.
class AutomaticLight {
public:
    // A picture's light, the stops it was asked with; whether it was taken.
    bool saw(double light, double stops, bool settled)
    {
        m_settled = settled;
        if (m_once && !settled) {
            return false;
        }
        m_once = settled;
        m_light = light / std::exp2(stops);
        return true;
    }

    std::optional<double> light() const { return m_light; }
    // Whether it stood still on the last picture.
    bool settled() const { return m_settled; }

private:
    std::optional<double> m_light;
    // Has it settled on any picture yet, and on the last one.
    bool m_once = false;
    bool m_settled = false;
};

// When a camera just opened may stand still: once its automatic exposure has found the light, which
// in the dark takes it longer than a second. One that never says so is not waited for forever.
class Metering {
public:
    // Pictures at 30 a second.
    static constexpr int Least = 30;
    static constexpr int Most = 150;

    // A picture came; true for the one from which on it may.
    bool saw(bool settled)
    {
        if (m_done) {
            return false;
        }
        ++m_pictures;
        m_done = m_pictures >= (settled ? Least : Most);
        return m_done;
    }

    bool done() const { return m_done; }

private:
    int m_pictures = 0;
    bool m_done = false;
};

} // namespace PhoneCamera
