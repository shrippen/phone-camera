#include "live_camera.h"

#include "photo_camera.h"
#include "screen.h"

#include <utility>

namespace PhoneCamera {

namespace {

// A photo comes within a second; a camera that sends none by then is opened anew.
constexpr int kPhotoWaitMs = 5000;
constexpr int kPhotoRows = 1536;        // 3 MP

LiveCamera::Error errorOf(CameraFlow::Fault fault)
{
    switch (fault) {
    case CameraFlow::Fault::None:
        return LiveCamera::NoError;
    case CameraFlow::Fault::Denied:
        return LiveCamera::Denied;
    case CameraFlow::Fault::Missing:
        return LiveCamera::Missing;
    case CameraFlow::Fault::Failed:
        return LiveCamera::Failed;
    }
    return LiveCamera::Failed;
}

} // namespace

LiveCamera::LiveCamera(QObject *parent)
    : LiveCamera(parent, &PhotoCamera::make)
{
}

LiveCamera::LiveCamera(QObject *parent, Make make)
    : QObject(parent)
    , m_make(std::move(make))
    , m_photoRows(kPhotoRows)
    , m_flow({[this] { return open(); }, [this] { close(); }, [this](CameraFlow::Fault) { Q_EMIT errorChanged(); }})
{
    m_wait.setInterval(kPhotoWaitMs);
    m_wait.setSingleShot(true);
    // A camera that sends no photo is as good as lost.
    connect(&m_wait, &QTimer::timeout, this, [this] { m_flow.lose(); });
    connect(&m_flow, &CameraFlow::answered, this, &LiveCamera::answered);
}

LiveCamera::~LiveCamera() = default;

bool LiveCamera::active() const
{
    return m_active;
}

bool LiveCamera::ready() const
{
    return m_ready;
}

bool LiveCamera::photoWaiting() const
{
    return m_waiting;
}

int LiveCamera::photoRows() const
{
    return m_photoRows;
}

void LiveCamera::setPhotoRows(int rows)
{
    if (m_photoRows == rows) {
        return;
    }
    m_photoRows = rows;
    Q_EMIT photoRowsChanged();
}

LiveCamera::Error LiveCamera::error() const
{
    return errorOf(m_flow.fault());
}

QVideoSink *LiveCamera::videoSink() const
{
    return m_sink;
}

void LiveCamera::setVideoSink(QVideoSink *sink)
{
    if (m_sink == sink) {
        return;
    }
    m_sink = sink;
    Q_EMIT videoSinkChanged();
}

void LiveCamera::setActive(bool active)
{
    if (m_active == active && (!active || error() == NoError)) {
        return;
    }
    const bool changed = std::exchange(m_active, active) != active;
    if (active) {
        m_flow.want();
    } else {
        m_flow.drop();
    }
    if (changed) {
        Q_EMIT activeChanged();
    }
}

bool LiveCamera::open()
{
    PhotoCamera::Events events;
    events.picture = m_flow.hear(CameraFlow::What::Picture, [this](QVideoFrame frame) { show(std::move(frame)); });
    events.photo = m_flow.hear(CameraFlow::What::Word, [this](const QByteArray &jpeg) { keep(jpeg); });
    events.lost = m_flow.lost();

    m_camera = m_make();
    return m_camera->open({Screen::rows(), m_photoRows}, std::move(events));
}

// A photo it had not sent yet is lost with it.
void LiveCamera::close()
{
    m_camera.reset();
    if (std::exchange(m_ready, false)) {
        Q_EMIT readyChanged();
    }
    m_wait.stop();
    if (std::exchange(m_waiting, false)) {
        Q_EMIT photoWaitingChanged();
        Q_EMIT photoLost();
    }
}

void LiveCamera::show(QVideoFrame frame)
{
    m_turn = int(frame.rotation());
    frame.setRotation(QtVideo::Rotation(Screen::upright(m_turn)));
    if (!std::exchange(m_ready, true)) {
        Q_EMIT readyChanged();
    }
    // Last: who reads the picture may stop the camera.
    if (m_sink) {
        m_sink->setVideoFrame(frame);
    }
}

bool LiveCamera::takePhoto()
{
    if (!m_camera || !m_ready || m_waiting) {
        return false;
    }
    m_camera->shoot(Screen::upright(m_turn));
    m_wait.start();
    m_waiting = true;
    Q_EMIT photoWaitingChanged();
    return true;
}

void LiveCamera::keep(const QByteArray &jpeg)
{
    if (!std::exchange(m_waiting, false)) {
        return;
    }
    m_wait.stop();
    Q_EMIT photoWaitingChanged();
    Q_EMIT photoTaken(jpeg);
}

} // namespace PhoneCamera
