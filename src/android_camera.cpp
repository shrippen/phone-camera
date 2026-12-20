#include "android_camera.h"

#include <QVideoFrameFormat>
#include <algorithm>
#include <cstring>

namespace PhoneCamera {

namespace AndroidCamera {

namespace {

// ACAMERA_SCALER_AVAILABLE_STREAM_CONFIGURATIONS: format, width, height, input, per entry.
constexpr int kConfigParts = 4;

void rows(const uint8_t *from, int fromRow, uchar *to, int toRow, int width, int height)
{
    for (int r = 0; r < height; ++r) {
        std::memcpy(to + r * toRow, from + r * fromRow, size_t(width));
    }
}

void gather(const uint8_t *from, int fromRow, int step, uchar *to, int toRow, int width, int height)
{
    for (int r = 0; r < height; ++r) {
        for (int c = 0; c < width; ++c) {
            to[r * toRow + c] = from[r * fromRow + c * step];
        }
    }
}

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

Planes planes(AImage *image, QSize size)
{
    uint8_t *y = nullptr;
    uint8_t *u = nullptr;
    uint8_t *v = nullptr;
    int yBytes = 0;
    int uBytes = 0;
    int vBytes = 0;
    int32_t yRow = 0;
    int32_t uvRow = 0;
    int32_t uvStep = 0;
    const bool whole = AImage_getPlaneData(image, 0, &y, &yBytes) == AMEDIA_OK
        && AImage_getPlaneData(image, 1, &u, &uBytes) == AMEDIA_OK
        && AImage_getPlaneData(image, 2, &v, &vBytes) == AMEDIA_OK
        && AImage_getPlaneRowStride(image, 0, &yRow) == AMEDIA_OK
        && AImage_getPlaneRowStride(image, 1, &uvRow) == AMEDIA_OK
        && AImage_getPlanePixelStride(image, 1, &uvStep) == AMEDIA_OK;
    if (!whole) {
        return {};
    }

    const bool nv21 = uvStep == 2 && u == v + 1;
    const bool nv12 = uvStep == 2 && v == u + 1;
    const auto kind = nv21 ? QVideoFrameFormat::Format_NV21
        : nv12             ? QVideoFrameFormat::Format_NV12
                           : QVideoFrameFormat::Format_YUV420P;
    Planes found{QVideoFrameFormat(size, kind), {}, uvStep};
    found.format.setColorSpace(QVideoFrameFormat::ColorSpace_BT601);
    found.format.setColorRange(QVideoFrameFormat::ColorRange_Full);

    QAbstractVideoBuffer::MapData &data = found.data;
    data.data[0] = y;
    data.dataSize[0] = yBytes;
    data.bytesPerLine[0] = yRow;
    data.bytesPerLine[1] = uvRow;
    if (nv21 || nv12) {
        data.planeCount = 2;
        data.data[1] = nv21 ? v : u;
        // Counted from the first of a pair, so the last one's partner is left out.
        data.dataSize[1] = (nv21 ? vBytes : uBytes) + 1;
        return found;
    }
    data.planeCount = 3;
    data.data[1] = u;
    data.data[2] = v;
    data.dataSize[1] = uBytes;
    data.dataSize[2] = vBytes;
    data.bytesPerLine[2] = uvRow;
    return found;
}

QVideoFrame copy(const Planes &planes)
{
    QVideoFrame made(planes.format);
    if (planes.data.planeCount == 0 || !made.map(QVideoFrame::WriteOnly)) {
        return {};
    }

    const auto &[count, row, data, size] = planes.data;
    const int w = made.width();
    const int h = made.height();
    rows(data[0], row[0], made.bits(0), made.bytesPerLine(0), w, h);
    if (count == 2) {
        rows(data[1], row[1], made.bits(1), made.bytesPerLine(1), w, h / 2);
    } else {
        gather(data[1], row[1], planes.chromaStep, made.bits(1), made.bytesPerLine(1), w / 2, h / 2);
        gather(data[2], row[2], planes.chromaStep, made.bits(2), made.bytesPerLine(2), w / 2, h / 2);
    }
    made.unmap();

    return made;
}

} // namespace AndroidCamera

} // namespace PhoneCamera
