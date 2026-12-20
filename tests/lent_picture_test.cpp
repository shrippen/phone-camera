// The camera's pictures are shown without a copy, and go back to it once
// (src/lent_picture.h). Built and run with the desktop app (CMakeLists.txt): a failure fails
// the build.
#include "lent_picture.h"

#include <QCoreApplication>
#include <cstdio>
#include <thread>
#include <vector>

using namespace PhoneCamera;

namespace {

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL lent_picture: %s\n", what);
        ++failures;
    }
}

constexpr int kWidth = 4;
constexpr int kHeight = 2;
constexpr int kRow = 8;

struct Memory {
    std::vector<uchar> luma = std::vector<uchar>(kRow * kHeight, 100);
    std::vector<uchar> chroma = std::vector<uchar>(kRow * kHeight / 2, 128);

    QAbstractVideoBuffer::MapData planes()
    {
        QAbstractVideoBuffer::MapData data;
        data.planeCount = 2;
        data.bytesPerLine[0] = data.bytesPerLine[1] = kRow;
        data.data[0] = luma.data();
        data.data[1] = chroma.data();
        data.dataSize[0] = int(luma.size());
        data.dataSize[1] = int(chroma.size());
        return data;
    }
};

void shownFromItsOwnMemory()
{
    Memory memory;
    int back = 0;
    {
        const QVideoFrameFormat format({kWidth, kHeight}, QVideoFrameFormat::Format_NV21);
        QVideoFrame frame = LentPicture::frame(format, memory.planes(), [&back] { ++back; });
        frame.setRotation(QtVideo::Rotation::Clockwise90);
        check(frame.isValid() && frame.size() == QSize(kWidth, kHeight), "a frame of the camera's size");
        check(frame.map(QVideoFrame::ReadOnly), "it can be read");
        check(frame.bits(0) == memory.luma.data() && frame.bits(1) == memory.chroma.data(), "the same memory, no copy");
        check(frame.bytesPerLine(0) == kRow, "with the camera's rows");
        frame.unmap();
        check(!frame.map(QVideoFrame::WriteOnly), "nobody writes into it");

        // The screen holds it longer than the page does, on a thread of its own.
        std::thread screen([held = frame]() mutable { held = {}; });
        screen.join();
        check(back == 0, "still held: not back");
    }
    check(back == 1, "back once");
}

void neverTheLastOne()
{
    LentPicture::Purse purse;
    for (int i = 0; i < LentPicture::Purse::Most; ++i) {
        check(purse.take(), "there is one to lend");
    }
    check(!purse.take(), "then none");
    purse.back();
    check(purse.take(), "one came back");
    check(!purse.take(), "and only one");
}

} // namespace

int main(int argc, char **argv)
{
    const QCoreApplication app(argc, argv);
    shownFromItsOwnMemory();
    neverTheLastOne();

    return failures == 0 ? 0 : 1;
}
