#include "live_camera.h"

#include "camera_app.h"
#include "permission.h"
#include "screen.h"

#include <QElapsedTimer>
#include <QDebug>
#include <QGuiApplication>

namespace PhoneCamera {

namespace {

// A photo comes within a second; a camera that sends none by then is opened anew.
constexpr int kPhotoWaitMs = 5000;
constexpr int kPhotoRows = 1536;        // 3 MP

} // namespace

LiveCamera::LiveCamera(QObject *parent, Make make)
    : QObject(parent)
    , m_make(std::move(make))
    , m_photoRows(kPhotoRows)
{
    m_wait.setInterval(kPhotoWaitMs);
    m_wait.setSingleShot(true);
    connect(&m_wait, &QTimer::timeout, this, [this] { lose(); });
    // The system takes the camera from an app out of sight (camera_hold.h).
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this] { hold(); });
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
    return m_error;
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
    if (m_active == active && (!active || m_error == NoError)) {
        return;
    }
    const bool changed = std::exchange(m_active, active) != active;
    if (active) {
        setError(NoError);
        ask();
    } else {
        stop();
    }
    if (changed) {
        Q_EMIT activeChanged();
    }
}

void LiveCamera::ask()
{
    const int asked = ++m_asks;
    PhoneCamera::ask(this, QCameraPermission{}, [this, asked](bool granted) {
        // Let go before the answer came, or asked again: no camera for this one.
        if (!m_active || asked != m_asks) {
            return;
        }
        m_granted = granted;
        if (granted) {
            hold();
        } else {
            setError(Denied);
        }
        Q_EMIT answered(granted);
    });
}

void LiveCamera::hold()
{
    const auto wish = m_active && m_granted ? CameraHold::Wish::Camera : CameraHold::Wish::None;
    const auto device = m_camera ? CameraHold::Device::Open : CameraHold::Device::Closed;
    switch (CameraHold::next(CameraApp::place(), wish, device)) {
    case CameraHold::Act::Start:
        start();
        return;
    case CameraHold::Act::Stop:
        stop();
        return;
    case CameraHold::Act::None:
        return;
    }
}

void LiveCamera::start()
{
    // From the camera's threads to this one; what an earlier camera still sends is dropped.
    const int run = ++m_run;
    const auto post = [this, run](auto act) {
        QMetaObject::invokeMethod(this, [this, run, act = std::move(act)]() mutable {
            if (run == m_run) {
                act();
            }
        }, Qt::QueuedConnection);
    };
    PhotoCamera::Events events;
    events.picture = [this, run](QVideoFrame frame) {
        if (!m_waitingPictures.take()) {
            return;
        }
        QMetaObject::invokeMethod(this, [this, run, frame = std::move(frame)] {
            m_waitingPictures.back();
            if (run == m_run) {
                show(frame);
            }
        }, Qt::QueuedConnection);
    };
    events.photo = [this, post](QByteArray jpeg) { post([this, jpeg = std::move(jpeg)] { keep(jpeg); }); };
    events.lost = [this, post] { post([this] { lose(); }); };

    // How long the start holds the Qt thread (logcat); the system opens the camera beside it
    // ("camera:opened", camera_stream.cpp).
    QElapsedTimer start;
    start.start();
    m_camera = m_make();
    if (!m_camera->open({Screen::rows(), m_photoRows}, std::move(events))) {
        stop();
        setError(Missing);
        return;
    }
    qInfo().noquote() << "timing camera:start" << start.elapsed();
    setError(NoError);
}

// A photo it had not sent yet is lost with it.
void LiveCamera::stop()
{
    ++m_run;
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

// Another app took the camera, or it sends no photo.
void LiveCamera::lose()
{
    const auto sent = m_ready ? CameraHold::Sent::Pictures : CameraHold::Sent::Nothing;
    const auto after = CameraHold::lost(CameraApp::place(), sent);
    stop();
    switch (after) {
    case CameraHold::After::Again:
        hold();
        return;
    case CameraHold::After::Tell:
        setError(Failed);
        return;
    case CameraHold::After::Wait:
        return;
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

void LiveCamera::setError(Error error)
{
    if (m_error == error) {
        return;
    }
    m_error = error;
    Q_EMIT errorChanged();
}

} // namespace PhoneCamera
