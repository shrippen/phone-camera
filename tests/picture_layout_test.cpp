// A picture keeps its colours, however the phone lays them out (src/picture_layout.h). Runs with the
// build: a failure fails it.
#include "picture_layout.h"

#include <cstdio>
#include <vector>

using namespace PhoneCamera;

namespace {

// Rows end in bytes that belong to nobody, as a phone's do.
constexpr QSize kSize{8, 4};
constexpr int kPadding = 5;
constexpr std::uint8_t kNobodys = 0xee;

int failures = 0;

void check(bool good, const char *how, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL picture_layout: %s: %s\n", how, what);
        failures++;
    }
}

// Each sample says where it belongs.
std::uint8_t luma(int x, int y) { return std::uint8_t(y * 16 + x); }
std::uint8_t cbAt(int x, int y) { return std::uint8_t(100 + y * 8 + x); }
std::uint8_t crAt(int x, int y) { return std::uint8_t(200 + y * 8 + x); }

// A picture in a phone's memory, with its colours `step` apart and Cr `offset` bytes after Cb (or
// before it); 0: in a plane of its own.
struct Memory {
    Memory(int step, int offset)
        : yRow(kSize.width() + kPadding)
        , colourRow(kSize.width() / 2 * step + kPadding)
        , y(yRow * kSize.height(), kNobodys)
        , colour(colourRow * kSize.height() + 2, kNobodys)
    {
        const int rows = kSize.height() / 2;
        const int columns = kSize.width() / 2;
        std::uint8_t *cb = colour.data() + (offset < 0 ? -offset : 0);
        std::uint8_t *cr = offset == 0 ? cb + colourRow * rows : cb + offset;
        for (int r = 0; r < kSize.height(); ++r) {
            for (int c = 0; c < kSize.width(); ++c) {
                y[r * yRow + c] = luma(c, r);
            }
        }
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < columns; ++c) {
                cb[r * colourRow + c * step] = cbAt(c, r);
                cr[r * colourRow + c * step] = crAt(c, r);
            }
        }
        // As Android counts: up to the plane's last sample.
        const int size = colourRow * (rows - 1) + (columns - 1) * step + 1;
        raw.planes = {{{y.data(), int(y.size()), yRow, 1}, {cb, size, colourRow, step}, {cr, size, colourRow, step}}};
    }

    std::int32_t yRow;
    std::int32_t colourRow;
    std::vector<std::uint8_t> y;
    std::vector<std::uint8_t> colour;
    PictureLayout::Raw raw;
};

// Cb and Cr of a colour sample, read as the format says.
std::pair<std::uint8_t, std::uint8_t> colourAt(QVideoFrameFormat::PixelFormat kind,
                                                const std::uint8_t *const *data, const int *row, int x, int y)
{
    if (kind == QVideoFrameFormat::Format_YUV420P) {
        return {data[1][y * row[1] + x], data[2][y * row[2] + x]};
    }
    const std::uint8_t *pair = data[1] + y * row[1] + x * 2;
    return kind == QVideoFrameFormat::Format_NV12 ? std::pair(pair[0], pair[1]) : std::pair(pair[1], pair[0]);
}

bool coloursFit(QVideoFrameFormat::PixelFormat kind, const std::uint8_t *const *data, const int *row)
{
    for (int y = 0; y < kSize.height() / 2; ++y) {
        for (int x = 0; x < kSize.width() / 2; ++x) {
            if (colourAt(kind, data, row, x, y) != std::pair(cbAt(x, y), crAt(x, y))) {
                return false;
            }
        }
    }
    return true;
}

void checkCopy(const char *how, const PictureLayout::Planes &planes)
{
    QVideoFrame copy = PictureLayout::copy(planes);
    if (!copy.map(QVideoFrame::ReadOnly)) {
        check(false, how, "a copy");
        return;
    }
    const std::uint8_t *data[] = {copy.bits(0), copy.bits(1), copy.bits(2)};
    const int row[] = {copy.bytesPerLine(0), copy.bytesPerLine(1), copy.bytesPerLine(2)};
    bool same = true;
    for (int y = 0; y < kSize.height(); ++y) {
        for (int x = 0; x < kSize.width(); ++x) {
            same = same && data[0][y * row[0] + x] == luma(x, y);
        }
    }
    check(same, how, "the copy's brightness");
    check(coloursFit(copy.pixelFormat(), data, row), how, "the copy's colours");
    copy.unmap();
}

enum class Shown { AsItLies, AsACopy };

void checkLayout(const char *how, int step, int offset, QVideoFrameFormat::PixelFormat kind, Shown shown)
{
    Memory memory(step, offset);
    const PictureLayout::Planes planes = PictureLayout::planes(memory.raw, kSize);
    check(planes.format.pixelFormat() == kind, how, "which it is");
    check(planes.direct() == (shown == Shown::AsItLies), how, "whether Qt can show it");
    if (planes.direct()) {
        check(coloursFit(kind, planes.data.data, planes.data.bytesPerLine), how, "its colours");
    }
    check(planes.format.colorSpace() == QVideoFrameFormat::ColorSpace_BT601
              && planes.format.colorRange() == QVideoFrameFormat::ColorRange_Full, how, "what its numbers mean");
    if (planes.data.planeCount == 3) {
        const auto &planesOf = memory.raw.planes;
        check(planes.data.dataSize[1] == planesOf[1].size && planes.data.dataSize[2] == planesOf[2].size, how,
              "each colour is whole");
    }
    if (planes.data.planeCount == 2) {
        const int last = (kSize.height() / 2 - 1) * memory.colourRow + kSize.width();
        check(planes.data.dataSize[1] == last, how, "the last pair is whole");
    }
    checkCopy(how, planes);
}

} // namespace

int main()
{
    checkLayout("NV21", 2, -1, QVideoFrameFormat::Format_NV21, Shown::AsItLies);
    checkLayout("NV12", 2, 1, QVideoFrameFormat::Format_NV12, Shown::AsItLies);
    checkLayout("apart, dense", 1, 0, QVideoFrameFormat::Format_YUV420P, Shown::AsItLies);
    checkLayout("apart, with gaps", 2, 0, QVideoFrameFormat::Format_YUV420P, Shown::AsACopy);

    return failures == 0 ? 0 : 1;
}
