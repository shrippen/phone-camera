#include "camera_flow.h"

#include "camera_hold.h"
#include "permission.h"
#include "picture_limit.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QGuiApplication>

namespace PhoneCamera {

struct CameraFlow::Line {
    Line(int from, What kind)
        : run(from)
        , what(kind)
    {
    }

    const int run;
    const What what;
    PictureLimit waiting{CameraHold::MostWaiting};
};

std::shared_ptr<CameraFlow::Line> CameraFlow::line(What what) const
{
    return std::make_shared<Line>(m_run, what);
}

// On the camera's thread.
bool CameraFlow::admits(Line &line)
{
    return line.what == What::Word || line.waiting.take();
}

void CameraFlow::pass(const std::shared_ptr<Line> &line, std::function<void()> act)
{
    QMetaObject::invokeMethod(this, [this, line, act = std::move(act)] {
        if (line->what != What::Word) {
            line->waiting.back();
        }
        if (line->run != m_run) {
            return;
        }
        m_sent = m_sent || line->what == What::Picture;
        act();
    }, Qt::QueuedConnection);
}

CameraFlow::CameraFlow(Steps steps, Where where)
    : m_steps(std::move(steps))
    , m_where(std::move(where))
{
    // A signal only asks where the app is now: Qt's come late and out of order.
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this] { hold(); });
}

void CameraFlow::want()
{
    if (m_wish && (m_open || m_asking)) {
        return;
    }
    m_wish = true;
    setFault(Fault::None);
    // Who heard of it may have let go.
    if (m_wish) {
        ask();
    }
}

void CameraFlow::drop()
{
    m_wish = false;
    m_asking = false;
    close();
}

void CameraFlow::fail(Fault fault)
{
    close();
    setFault(fault);
}

std::function<void()> CameraFlow::lost()
{
    return hear(What::Word, [this] { lose(); });
}

void CameraFlow::ask()
{
    const int asked = ++m_asks;
    m_asking = true;
    PhoneCamera::ask(this, QCameraPermission{}, [this, asked](bool granted) {
        // Let go before the answer came, or asked again: no camera for this one.
        if (!m_asking || asked != m_asks) {
            return;
        }
        m_asking = false;
        m_granted = granted;
        if (granted) {
            hold();
        } else {
            setFault(Fault::Denied);
        }
        Q_EMIT answered(granted);
    });
}

void CameraFlow::hold()
{
    const auto wish = m_wish && m_granted ? CameraHold::Wish::Camera : CameraHold::Wish::None;
    const auto device = m_open ? CameraHold::Device::Open : CameraHold::Device::Closed;
    switch (CameraHold::next(m_where(), wish, device)) {
    case CameraHold::Act::Start:
        start();
        return;
    case CameraHold::Act::Stop:
        close();
        return;
    case CameraHold::Act::None:
        return;
    }
}

void CameraFlow::start()
{
    ++m_run;
    m_sent = false;
    m_open = true;

    // How long the start holds the Qt thread (logcat); the system opens the camera beside it
    // ("camera:opened", camera_stream.cpp).
    QElapsedTimer clock;
    clock.start();
    if (!m_steps.open()) {
        fail(Fault::Missing);
        return;
    }
    qInfo().noquote() << "timing camera:start" << clock.elapsed();
    setFault(Fault::None);
}

void CameraFlow::close()
{
    if (!m_open) {
        return;
    }
    m_open = false;
    ++m_run;
    m_steps.close();
}

// Another app took the camera, or it does not start.
void CameraFlow::lose()
{
    const auto after = CameraHold::lost(m_where(), m_sent ? CameraHold::Sent::Pictures : CameraHold::Sent::Nothing);
    close();
    switch (after) {
    case CameraHold::After::Again:
        hold();
        return;
    case CameraHold::After::Tell:
        setFault(Fault::Failed);
        return;
    case CameraHold::After::Wait:
        return;
    }
}

void CameraFlow::setFault(Fault fault)
{
    if (m_fault == fault) {
        return;
    }
    m_fault = fault;
    m_steps.tell(fault);
}

} // namespace PhoneCamera
