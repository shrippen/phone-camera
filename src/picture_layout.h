#pragma once

#include <QAbstractVideoBuffer>
#include <QSize>
#include <QVideoFrame>
#include <QVideoFrameFormat>
#include <array>
#include <cstdint>

namespace PhoneCamera {

// How a camera laid out a picture in memory: the brightness (Y) in one plane, the colours (Cb, Cr)
// in half its rows and columns in one of three ways. Taken for another one, the colours are wrong, on some phones
// only.
//
//   NV21     Cr Cb Cr Cb ...        most phones
//   NV12     Cb Cr Cb Cr ...
//   apart    Cb Cb ... / Cr Cr ...  dense, or with gaps Qt cannot show
//
// No device, so it is tested (tests/picture_layout_test.cpp).
namespace PictureLayout {

// `row`: bytes from one row to the next; `step`: from one sample to the next.
struct Plane {
    std::uint8_t *bytes = nullptr;
    int size = 0;
    std::int32_t row = 0;
    std::int32_t step = 0;
};
// Y, Cb, Cr as the camera tells them. Cb and Cr of NV21 and NV12 overlap, a byte apart.
struct Raw {
    std::array<Plane, 3> planes;
};

// The same as Qt takes it.
struct Planes {
    QVideoFrameFormat format;
    QAbstractVideoBuffer::MapData data;
    // From one colour sample to the next.
    int chromaStep = 0;

    // Qt shows it as it lies.
    bool direct() const { return data.planeCount == 2 || (data.planeCount == 3 && chromaStep == 1); }
};
Planes planes(const Raw &raw, QSize size);

// A picture of our own, copied from `planes`. Invalid if there is no memory for it.
QVideoFrame copy(const Planes &planes);

} // namespace PictureLayout

} // namespace PhoneCamera
