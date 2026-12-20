// When the light meter's camera runs (src/camera_hold.h), replayed with what the Pixel 4 did
// on 14.12.2026. Built and run with the desktop app (CMakeLists.txt): a failure fails the build.
#include "camera_hold.h"

#include <cstdio>
#include <vector>

using namespace PhoneCamera;

namespace {

using Act = CameraHold::Act;
using Place = CameraHold::Place;
using Wish = CameraHold::Wish;

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL camera_hold: %s\n", what);
        failures++;
    }
}

// A page that wants the camera, and whether it is open after each signal. Each signal asks the
// system where the app is now; what the signal itself says does not count.
bool replay(const std::vector<Place> &placeAtEachSignal)
{
    bool open = true;
    for (const Place place : placeAtEachSignal) {
        const Act act = CameraHold::next(place, Wish::Camera, open ? CameraHold::Device::Open : CameraHold::Device::Closed);
        if (act == Act::Start) {
            open = true;
        }
        if (act == Act::Stop) {
            open = false;
        }
    }
    return open;
}

// Screen off: "inactive" came after "suspended", both while the phone slept.
void sleepCloses()
{
    check(!replay({Place::Away, Place::Away}), "asleep, the camera is closed");
}

// Unlocked: "active", then the late "suspended" of the screen going off, both handled with the app
// in front again. The camera closed on that late signal and never came back.
void lateSignalKeepsCamera()
{
    check(replay({Place::Away, Place::Front, Place::Front}), "back in front, the camera runs whatever came late");
}

void noWishNoCamera()
{
    check(CameraHold::next(Place::Front, Wish::None, CameraHold::Device::Closed) == Act::None,
          "no page wants the camera: it stays closed");
}

// Android's importance of the process (ActivityManager.RunningAppProcessInfo).
void importance()
{
    check(CameraHold::place(100) == Place::Front, "foreground is in front");
    check(CameraHold::place(325) == Place::Away, "top but asleep is away");
    check(CameraHold::place(400) == Place::Away, "cached is away");
}

// While Qt's event loop stands still, pictures must not pile up (1.9 GB in a minute asleep).
void backlogIsBounded()
{
    CameraHold::Backlog backlog;
    int admitted = 0;
    for (int i = 0; i < 1000; ++i) {
        admitted += backlog.enter() ? 1 : 0;
    }
    check(admitted == CameraHold::Backlog::Most, "no more pictures wait than the backlog holds");

    backlog.leave();
    check(backlog.enter(), "one taken, one more may wait");
}

// The system took the camera, or it never started.
void aLostCamera()
{
    using After = CameraHold::After;
    using Sent = CameraHold::Sent;
    check(CameraHold::lost(Place::Front, Sent::Pictures) == After::Again, "it ran: once more");
    check(CameraHold::lost(Place::Front, Sent::Nothing) == After::Tell, "it never did: it would only fail again, without end");
    check(CameraHold::lost(Place::Away, Sent::Pictures) == After::Wait, "out of sight: when the app is back");
    check(CameraHold::lost(Place::Away, Sent::Nothing) == After::Wait, "also just opened");
}

}

int main()
{
    sleepCloses();
    aLostCamera();
    lateSignalKeepsCamera();
    noWishNoCamera();
    importance();
    backlogIsBounded();
    return failures == 0 ? 0 : 1;
}
