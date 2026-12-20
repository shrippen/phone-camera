#include "photo_camera.h"

#include "android_camera.h"
#include "camera_stream.h"
#include "picture_size.h"

namespace PhoneCamera {

namespace {

// When the camera offers no 4:3 size of its own.
constexpr QSize kFallbackSize{640, 480};

QSize sizeOf(const ACameraMetadata *facts, int32_t format, int rows)
{
    const QSize size = sizeFor(AndroidCamera::sizes(facts, format), rows);
    return size.isValid() ? size : kFallbackSize;
}

class AndroidPhoto final : public PhotoCamera
{
public:
    bool open(Rows rows, Events events) override
    {
        if (!find(rows)) {
            return false;
        }

        CameraStream::Events own;
        own.picture = [turn = QtVideo::Rotation(m_turn), show = std::move(events.picture)](qint64, QVideoFrame picture) {
            picture.setRotation(turn);
            show(std::move(picture));
        };
        own.result = [](const ACameraMetadata *) {};
        own.photo = std::move(events.photo);
        own.lost = std::move(events.lost);

        m_stream.open(m_id.constData(), {m_picture, m_photo}, std::move(own), [](ACaptureRequest *) {});
        return true;
    }

    void shoot(int turn) override { m_stream.shoot(turn); }

private:
    // The system's first back camera: its main one.
    bool find(Rows rows)
    {
        m_id.clear();
        m_stream.look([this, rows](const char *id, const ACameraMetadata *facts) {
            if (!AndroidCamera::has(facts, ACAMERA_LENS_FACING, ACAMERA_LENS_FACING_BACK)) {
                return CameraStream::Search::GoOn;
            }
            ACameraMetadata_const_entry turn{};
            m_id = id;
            m_picture = sizeOf(facts, AIMAGE_FORMAT_YUV_420_888, rows.picture);
            m_photo = sizeOf(facts, AIMAGE_FORMAT_JPEG, rows.photo);
            m_turn = AndroidCamera::entry(facts, ACAMERA_SENSOR_ORIENTATION, &turn) ? turn.data.i32[0] : 0;
            return CameraStream::Search::Found;
        });
        return !m_id.isEmpty();
    }

    QByteArray m_id;
    QSize m_picture;
    QSize m_photo;
    int m_turn = 0;
    // Last: nothing more comes from it before the rest goes.
    CameraStream m_stream;
};

} // namespace

std::unique_ptr<PhotoCamera> PhotoCamera::make()
{
    return std::make_unique<AndroidPhoto>();
}

bool PhotoCamera::available()
{
    return true;
}

} // namespace PhoneCamera
