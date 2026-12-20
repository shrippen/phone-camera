#include "lent_picture.h"

#include <memory>
#include <utility>

namespace PhoneCamera {

namespace LentPicture {

namespace {

class Buffer final : public QAbstractVideoBuffer
{
public:
    Buffer(const QVideoFrameFormat &format, const MapData &planes, std::function<void()> back)
        : m_format(format)
        , m_planes(planes)
        , m_back(std::move(back))
    {
    }
    ~Buffer() override { m_back(); }

    // The camera's picture is only read.
    MapData map(QVideoFrame::MapMode mode) override { return mode == QVideoFrame::ReadOnly ? m_planes : MapData{}; }
    QVideoFrameFormat format() const override { return m_format; }

private:
    QVideoFrameFormat m_format;
    MapData m_planes;
    std::function<void()> m_back;
};

} // namespace

QVideoFrame frame(const QVideoFrameFormat &format, const QAbstractVideoBuffer::MapData &planes, std::function<void()> back)
{
    return QVideoFrame(std::make_unique<Buffer>(format, planes, std::move(back)));
}

} // namespace LentPicture

} // namespace PhoneCamera
