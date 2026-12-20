#include "photo_camera.h"

#include <QBuffer>
#include <QCamera>
#include <QCameraDevice>
#include <QDebug>
#include <QImageCapture>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QTransform>
#include <QVideoSink>

namespace PhoneCamera {

namespace {

// The back camera of a phone; the system's own choice elsewhere.
QCameraDevice mainCamera()
{
    for (const QCameraDevice &device : QMediaDevices::videoInputs()) {
        if (device.position() == QCameraDevice::BackFace) {
            return device;
        }
    }
    return QMediaDevices::defaultVideoInput();
}

// In the camera's own sizes: `Rows` is a wish.
class QtPhoto final : public PhotoCamera
{
public:
    bool open(Rows, Events events) override
    {
        const QCameraDevice device = mainCamera();
        if (device.isNull()) {
            return false;
        }

        m_events = std::move(events);
        m_camera = std::make_unique<QCamera>(device);
        m_session.setCamera(m_camera.get());
        m_session.setVideoSink(&m_sink);
        m_session.setImageCapture(&m_capture);

        QObject::connect(&m_sink, &QVideoSink::videoFrameChanged, &m_sink, [this](const QVideoFrame &frame) {
            if (frame.isValid()) {
                m_events.picture(frame);
            }
        });
        QObject::connect(&m_capture, &QImageCapture::imageCaptured, &m_capture, [this](int, const QImage &image) { keep(image); });
        QObject::connect(&m_capture, &QImageCapture::errorOccurred, &m_capture, [this](int, QImageCapture::Error, const QString &why) {
            qWarning().noquote() << "camera:failed photo" << why;
            m_events.lost();
        });
        QObject::connect(m_camera.get(), &QCamera::errorOccurred, m_camera.get(), [this](QCamera::Error error, const QString &why) {
            if (error != QCamera::NoError) {
                qWarning().noquote() << "camera:failed device" << why;
                m_events.lost();
            }
        });
        m_camera->start();
        return true;
    }

    void shoot(int turn) override
    {
        m_turn = turn;
        m_capture.capture();
    }

private:
    void keep(const QImage &image)
    {
        QByteArray jpeg;
        QBuffer buffer(&jpeg);
        buffer.open(QIODevice::WriteOnly);
        if (!image.transformed(QTransform().rotate(m_turn)).save(&buffer, "JPG")) {
            qWarning() << "camera:failed jpeg" << image.size();
            m_events.lost();
            return;
        }
        m_events.photo(jpeg);
    }

    Events m_events;
    int m_turn = 0;
    std::unique_ptr<QCamera> m_camera;
    QVideoSink m_sink;
    QImageCapture m_capture;
    // Last: it lets go of the others first.
    QMediaCaptureSession m_session;
};

} // namespace

std::unique_ptr<PhotoCamera> PhotoCamera::make()
{
    return std::make_unique<QtPhoto>();
}

} // namespace PhoneCamera
