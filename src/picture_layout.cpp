#include "picture_layout.h"

#include <cstring>

namespace PhoneCamera {

namespace PictureLayout {

namespace {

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

// How the colours lie.
QVideoFrameFormat::PixelFormat kindOf(const Plane &cb, const Plane &cr)
{
    if (cb.step != 2) {
        return QVideoFrameFormat::Format_YUV420P;
    }
    if (cb.bytes == cr.bytes + 1) {
        return QVideoFrameFormat::Format_NV21;
    }
    return cr.bytes == cb.bytes + 1 ? QVideoFrameFormat::Format_NV12 : QVideoFrameFormat::Format_YUV420P;
}

void put(const Plane &plane, int size, int at, QAbstractVideoBuffer::MapData *data)
{
    data->data[at] = plane.bytes;
    data->dataSize[at] = size;
    data->bytesPerLine[at] = plane.row;
}

} // namespace

Planes planes(const Raw &raw, QSize size)
{
    const auto &[y, cb, cr] = raw.planes;
    const QVideoFrameFormat::PixelFormat kind = kindOf(cb, cr);

    Planes found{QVideoFrameFormat(size, kind), {}, cb.step};
    found.format.setColorSpace(QVideoFrameFormat::ColorSpace_BT601);
    found.format.setColorRange(QVideoFrameFormat::ColorRange_Full);

    put(y, y.size, 0, &found.data);
    if (kind == QVideoFrameFormat::Format_YUV420P) {
        put(cb, cb.size, 1, &found.data);
        put(cr, cr.size, 2, &found.data);
        found.data.planeCount = 3;
        return found;
    }
    // Counted from the first of a pair, so the last one's partner is left out.
    const Plane &first = kind == QVideoFrameFormat::Format_NV21 ? cr : cb;
    put(first, first.size + 1, 1, &found.data);
    found.data.planeCount = 2;
    return found;
}

QVideoFrame copy(const Planes &planes)
{
    QVideoFrame made(planes.format);
    if (!made.map(QVideoFrame::WriteOnly)) {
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

} // namespace PictureLayout

} // namespace PhoneCamera
