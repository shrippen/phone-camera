// What a page sees of the camera (include/live_camera.h), with a camera made up in place of the
// phone's. Runs with the build: a failure fails it.
#include "live_camera.h"
#include "photo_camera.h"

#include <QGuiApplication>
#include <QVideoFrameFormat>
#include <cstdio>

using namespace PhoneCamera;

namespace {

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL live_camera: %s\n", what);
        failures++;
    }
}

// What the made-up cameras were told, and the events of the newest.
struct Phone {
    enum class Has { Camera, None };

    Has has = Has::Camera;
    int opened = 0;
    int open = 0;
    int shots = 0;
    PhotoCamera::Rows rows;
    PhotoCamera::Events events;
};

class MadeUp final : public PhotoCamera
{
public:
    explicit MadeUp(Phone *phone)
        : m_phone(phone)
    {
        ++m_phone->open;
    }
    ~MadeUp() override { --m_phone->open; }

    bool open(Rows rows, Events events) override
    {
        ++m_phone->opened;
        m_phone->rows = rows;
        m_phone->events = std::move(events);
        return m_phone->has == Phone::Has::Camera;
    }
    void shoot(int) override { ++m_phone->shots; }

private:
    Phone *m_phone;
};

void settle()
{
    for (int i = 0; i < 20; ++i) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
}

struct Page {
    Phone phone;
    LiveCamera camera{nullptr, [this] { return std::make_unique<MadeUp>(&phone); }};

    void picture()
    {
        phone.events.picture(QVideoFrame(QVideoFrameFormat(QSize(64, 48), QVideoFrameFormat::Format_NV12)));
        settle();
    }
    void lose()
    {
        phone.events.lost();
        settle();
    }
    void start()
    {
        camera.setActive(true);
        settle();
        picture();
    }
};

void testPhoto()
{
    Page page;
    int taken = 0;
    QObject::connect(&page.camera, &LiveCamera::photoTaken, [&taken] { ++taken; });
    page.camera.setPhotoRows(1000);
    check(!page.camera.takePhoto(), "no photo before it runs");
    page.start();
    check(page.camera.ready() && page.phone.rows.photo == 1000, "it runs with the size wanted");

    check(page.camera.takePhoto() && page.camera.photoWaiting(), "a photo is on its way");
    check(!page.camera.takePhoto() && page.phone.shots == 1, "one at a time");
    page.phone.events.photo("jpeg");
    settle();
    check(taken == 1 && !page.camera.photoWaiting(), "and here");

    page.camera.setActive(false);
    check(page.phone.open == 0 && !page.camera.ready(), "let go");
}

void testLost()
{
    Page page;
    int lost = 0;
    QObject::connect(&page.camera, &LiveCamera::photoLost, [&lost] { ++lost; });
    page.start();
    page.camera.takePhoto();
    page.lose();
    check(lost == 1 && !page.camera.photoWaiting(), "its photo is lost with it");
    check(page.phone.opened == 2 && page.phone.open == 1, "one that ran starts again");

    // Now it sends no picture: once more would only fail again.
    page.lose();
    check(page.camera.error() == LiveCamera::Failed && page.phone.open == 0, "then it is told");

    page.start();
    check(page.camera.ready() && page.camera.error() == LiveCamera::NoError, "asked for again it tries anew");
}

// Back in front, one that failed is tried again without a word from the page.
void testBack()
{
    Page page;
    page.camera.setActive(true);
    settle();
    page.lose();
    check(page.camera.error() == LiveCamera::Failed && page.phone.opened == 1, "it never sent a picture");

    Q_EMIT qGuiApp->applicationStateChanged(Qt::ApplicationActive);
    settle();
    check(page.camera.error() == LiveCamera::NoError && page.phone.opened == 2, "back in front it is tried again");
}

// Who reads the pictures may stop the camera at one (a QR code found).
void testStopAtPicture()
{
    Page page;
    QVideoSink sink;
    page.camera.setVideoSink(&sink);
    QObject::connect(&sink, &QVideoSink::videoFrameChanged, [&page] { page.camera.setActive(false); });
    page.start();
    check(!page.camera.ready() && page.phone.open == 0, "stopped at a picture it is not ready");
}

// What a camera still sends after it was let go belongs to nobody.
void testLate()
{
    Page page;
    page.start();
    const PhotoCamera::Events before = page.phone.events;
    page.camera.setActive(false);
    before.picture(QVideoFrame());
    before.lost();
    settle();
    check(!page.camera.ready() && page.camera.error() == LiveCamera::NoError && page.phone.opened == 1, "nothing of an earlier one");
}

void testNone()
{
    Page page;
    page.phone.has = Phone::Has::None;
    page.camera.setActive(true);
    settle();
    check(page.camera.error() == LiveCamera::Missing && page.phone.open == 0, "a phone without one");
}

} // namespace

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    testPhoto();
    testLost();
    testBack();
    testStopAtPicture();
    testLate();
    testNone();

    return failures == 0 ? 0 : 1;
}
