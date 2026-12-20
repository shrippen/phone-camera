#pragma once

#include "picture_layout.h"
#include "sensor_light.h"

#include <QSize>
#include <camera/NdkCameraMetadata.h>
#include <camera/NdkCaptureRequest.h>
#include <media/NdkImage.h>
#include <optional>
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

// Where a picture's bytes lie (picture_layout.h); nothing if it cannot be read.
std::optional<PictureLayout::Raw> raw(const AImage *image);

} // namespace AndroidCamera

} // namespace PhoneCamera
