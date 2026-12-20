#pragma once

#include <QAbstractVideoBuffer>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <functional>

namespace PhoneCamera {

// A picture shown from the camera's own memory, not from a copy. It is the camera's again once
// nobody holds the frame. Plain Qt without a device, so it is tested (tests/lent_picture_test.cpp).
//
//   camera's memory ── frame() ──> screen, measuring ... last one gone ──> `back`
namespace LentPicture {

// `planes` stays readable until `back` is called: once, on the thread that lets go last.
QVideoFrame frame(const QVideoFrameFormat &format, const QAbstractVideoBuffer::MapData &planes, std::function<void()> back);

// How many pictures may be out (picture_limit.h). A camera has only so many and stands still without
// one, so past these a picture must be copied.
constexpr int Most = 4;

} // namespace LentPicture

} // namespace PhoneCamera
