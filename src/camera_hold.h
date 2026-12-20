#pragma once

#include <atomic>

namespace PhoneCamera {

// When an app's camera runs. On Android Qt stops its event loop before the app hears
// "suspended", so that signal can come only on waking, after "active" (Pixel 4, 14.12.2026: the
// camera closed on unlock and never came back), and "inactive" came after "suspended". So a signal
// only asks the system where the app is now (`place`), and this decides from that.
//
//   in front, a page wants it, closed ─► Start
//   away (asleep, behind another app), open ─► Stop
//
// Only the rule, no device: its users do what it says.
class CameraHold
{
public:
    enum class Place { Front, Away };
    enum class Wish { Camera, None };
    enum class Device { Open, Closed };
    enum class Act { None, Start, Stop };

    // ActivityManager.RunningAppProcessInfo.IMPORTANCE_FOREGROUND
    static constexpr int Foreground = 100;

    // Android's importance of the process: in front only as the foreground one, not asleep on top.
    static Place place(int importance) { return importance == Foreground ? Place::Front : Place::Away; }

    static Act next(Place place, Wish wish, Device device)
    {
        if (place == Place::Away) {
            return device == Device::Open ? Act::Stop : Act::None;
        }
        return wish == Wish::Camera && device == Device::Closed ? Act::Start : Act::None;
    }

    // The system took the camera, or it did not start. One that never sent a picture would only
    // fail again, without end. Out of sight it waits for the app to be back.
    enum class Sent { Pictures, Nothing };
    enum class After { Again, Tell, Wait };
    static After lost(Place place, Sent sent)
    {
        if (place == Place::Away) {
            return After::Wait;
        }
        return sent == Sent::Pictures ? After::Again : After::Tell;
    }

    // Pictures on their way to the Qt thread. While its event loop stands still they would pile up
    // (1.9 GB in a minute asleep): past `Most` the camera's picture is dropped.
    class Backlog
    {
    public:
        static constexpr int Most = 4;

        // From the camera's thread: whether the picture may wait.
        bool enter()
        {
            if (m_waiting.fetch_add(1) < Most) {
                return true;
            }
            m_waiting.fetch_sub(1);
            return false;
        }
        // On the Qt thread, once it is taken.
        void leave() { m_waiting.fetch_sub(1); }

    private:
        std::atomic<int> m_waiting{0};
    };
};

} // namespace PhoneCamera
