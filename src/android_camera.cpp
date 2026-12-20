#include "android_camera.h"

#include <algorithm>

namespace PhoneCamera {

namespace AndroidCamera {

namespace {

// ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS: format, width, height, input, per entry.
constexpr int kConfigParts = 4;

} // namespace

bool entry(const ACameraMetadata *facts, uint32_t tag, ACameraMetadata_const_entry *e)
{
    return ACameraMetadata_getConstEntry(facts, tag, e) == ACAMERA_OK && e->count > 0;
}

bool has(const ACameraMetadata *facts, uint32_t tag, uint8_t value)
{
    ACameraMetadata_const_entry e{};
    if (!entry(facts, tag, &e)) {
        return false;
    }
    return std::find(e.data.u8, e.data.u8 + e.count, value) != e.data.u8 + e.count;
}

void setLight(ACaptureRequest *request, const SensorLight::Split &split)
{
    const uint8_t off = ACAMERA_CONTROL_AE_MODE_OFF;
    ACaptureRequest_setEntry_u8(request, ACAMERA_CONTROL_AE_MODE, 1, &off);
    ACaptureRequest_setEntry_i64(request, ACAMERA_SENSOR_EXPOSURE_TIME, 1, &split.ns);
    ACaptureRequest_setEntry_i32(request, ACAMERA_SENSOR_SENSITIVITY, 1, &split.iso);
}

bool sensorLight(const ACameraMetadata *facts, SensorLight *sensor)
{
    ACameraMetadata_const_entry time{};
    ACameraMetadata_const_entry iso{};
    if (!has(facts, ACAMERA_REQUEST_AVAILABLE_CAPABILITIES, ACAMERA_REQUEST_AVAILABLE_CAPABILITIES_MANUAL_SENSOR)
        || !entry(facts, ACAMERA_SENSOR_INFO_EXPOSURE_TIME_RANGE, &time)
        || !entry(facts, ACAMERA_SENSOR_INFO_SENSITIVITY_RANGE, &iso)) {
        return false;
    }
    *sensor = {time.data.i64[0], time.data.i64[1], iso.data.i32[0], iso.data.i32[1]};
    return true;
}

std::vector<QSize> sizes(const ACameraMetadata *facts, int32_t format)
{
    std::vector<QSize> found;
    ACameraMetadata_const_entry e{};
    if (!entry(facts, ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS, &e)) {
        return found;
    }
    for (uint32_t i = 0; i + kConfigParts <= e.count; i += kConfigParts) {
        const int32_t *c = e.data.i32 + i;
        const bool output = c[3] == ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS_OUTPUT;
        if (c[0] == format && output && c[1] * 3 == c[2] * 4) {
            found.emplace_back(c[1], c[2]);
        }
    }

    return found;
}

std::optional<PictureLayout::Raw> raw(const AImage *image)
{
    PictureLayout::Raw found;
    for (int i = 0; i < int(found.planes.size()); ++i) {
        PictureLayout::Plane &plane = found.planes[i];
        const bool read = AImage_getPlaneData(image, i, &plane.bytes, &plane.size) == AMEDIA_OK
            && AImage_getPlaneRowStride(image, i, &plane.row) == AMEDIA_OK
            && AImage_getPlanePixelStride(image, i, &plane.step) == AMEDIA_OK;
        if (!read) {
            return {};
        }
    }
    return found;
}

} // namespace AndroidCamera

} // namespace PhoneCamera
