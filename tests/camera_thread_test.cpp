// Orders to the camera hold nobody up and are done one after the other
// (src/camera_thread.h). Built and run with the desktop app (CMakeLists.txt): a failure fails
// the build.
#include "camera_thread.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <atomic>
#include <cstdio>

using namespace PhoneCamera;

namespace {

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL camera_thread: %s\n", what);
        ++failures;
    }
}

// The system's 0.3 s and more, against one picture of the screen.
constexpr int kSlow = 300;
constexpr int kAtOnce = 100;

} // namespace

int main(int argc, char **argv)
{
    const QCoreApplication app(argc, argv);
    CameraThread camera;
    std::atomic<int> closed{0};
    std::atomic<bool> inOrder{true};

    QElapsedTimer clock;
    clock.start();
    camera.run([&closed] {
        QThread::msleep(kSlow);
        closed = 1;
    });
    camera.run([&closed, &inOrder] { inOrder = closed.exchange(2) == 1; });
    check(clock.elapsed() < kAtOnce, "the one who orders goes on at once");

    camera.settle();
    check(closed == 2, "all is done");
    check(inOrder, "one after the other");

    return failures == 0 ? 0 : 1;
}
