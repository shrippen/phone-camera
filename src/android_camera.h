#pragma once

#include "sensor_light.h"

#include <QAbstractVideoBuffer>
#include <QSize>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <camera/NdkCameraMetadata.h>
#include <camera/NdkCaptureRequest.h>
#include <media/NdkImage.h>
#include <vector>

namespace PhoneCamera {

// How the users of camera2 read and write its data (camera_stream.h). Android only.
namespace AndroidCamera {

// The entry of a tag; false without one.
bool entry(const ACameraMetadata *facts, uint32_t tag, ACameraMetadata_const_entry *e);

// Whether `value` is one of those of a tag.
bool has(const ACameraMetadata *facts, uint32_t tag, uint8_t value);

// The 4:3 sizes in which the camera gives pictures of `format` (AIMAGE_FORMATS).
std::vector<QSize> sizes(const ACameraMetadata *facts, int32_t format);

// What the sensor can, for an exposure of ours; false for a camera that takes none.
bool sensorLight(const ACameraMetadata *facts, SensorLight *sensor);

// Asks for an exposure of ours in place of the automatic one.
void setLight(ACaptureRequest *request, const SensorLight::Split &split);

// A picture as the camera laid it out: Y, then Cb and Cr. They lie in turn in one plane on most
// phones (NV21 or NV12); on others apart, and those Qt cannot show as they lie unless they are
// dense. Without planes if it cannot be read.
struct Planes {
    QVideoFrameFormat format;
    QAbstractVideoBuffer::MapData data;
    // From one chroma sample to the next.
    int chromaStep = 0;

    // Qt shows it as it lies.
    bool direct() const { return data.planeCount == 2 || (data.planeCount == 3 && chromaStep == 1); }
};
Planes planes(AImage *image, QSize size);

// A picture of our own, copied from `planes`. Invalid if there is nothing to copy.
QVideoFrame copy(const Planes &planes);

} // namespace AndroidCamera

} // namespace PhoneCamera
