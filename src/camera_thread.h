#pragma once

#include <QThreadPool>
#include <utility>

namespace PhoneCamera {

// The one thread that gives the system's camera its orders. Opening and closing take it 0.1 to 0.3 s
// (Pixel 4), in which the page would stand still. One order after the other, so a camera opens only
// once the one before is closed: the system gives it only to one.
//
//   page ── open, change, shoot, close ──> back at once
//                 └──> system, in that order
//
// Plain Qt without a device, so it is tested (tests/camera_thread_test.cpp).
class CameraThread
{
public:
    static CameraThread &instance()
    {
        static CameraThread thread;
        return thread;
    }

    CameraThread() { m_thread.setMaxThreadCount(1); }
    // The last camera is closed before the app is gone.
    ~CameraThread() { settle(); }

    template<typename Order>
    void run(Order &&order)
    {
        m_thread.start(std::forward<Order>(order));
    }
    // Waits until all that was ordered is done.
    void settle() { m_thread.waitForDone(); }

private:
    QThreadPool m_thread;
};

} // namespace PhoneCamera
