// When a page's camera is opened, let go and started anew (include/camera_flow.h), with a camera made up
// and an app that is where the test says. Runs with the build: a failure fails it.
#include "camera_flow.h"
#include "camera_hold.h"

#include <QGuiApplication>
#include <cstdio>
#include <memory>
#include <vector>

using namespace PhoneCamera;

namespace {

using Fault = CameraFlow::Fault;
using Place = CameraHold::Place;
using What = CameraFlow::What;

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL camera_flow: %s\n", what);
        failures++;
    }
}

void settle()
{
    for (int i = 0; i < 20; ++i) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
}

struct App {
    Place place = Place::Front;
    bool fits = true;
    int opened = 0;
    int closed = 0;
    std::vector<Fault> told;
    std::vector<int> pictures;
    // What the newest camera calls.
    std::function<void(int)> picture;
    std::function<void()> lost;

    CameraFlow flow{{[this] { return open(); }, [this] { ++closed; }, [this](Fault fault) { told.push_back(fault); }},
                    [this] { return place; }};

    bool open()
    {
        ++opened;
        picture = flow.hear(What::Picture, [this](int number) { pictures.push_back(number); });
        lost = flow.lost();
        return fits;
    }
    void want()
    {
        flow.want();
        settle();
    }
    void go(Place to)
    {
        place = to;
        Q_EMIT qGuiApp->applicationStateChanged(Qt::ApplicationActive);
        settle();
    }
    void send(int number)
    {
        picture(number);
        settle();
    }
    void lose()
    {
        lost();
        settle();
    }
};

void openAndLetGo()
{
    App app;
    app.want();
    check(app.flow.isOpen() && app.opened == 1, "wanted and allowed it opens");
    app.want();
    check(app.opened == 1, "asked for again it stays");

    app.flow.drop();
    check(!app.flow.isOpen() && app.closed == 1, "let go");
    app.flow.drop();
    check(app.closed == 1, "once");

    app.flow.want();
    app.flow.drop();
    settle();
    check(app.opened == 1, "let go before the answer came: none");
}

void outOfSight()
{
    App app;
    app.want();
    app.go(Place::Away);
    check(app.closed == 1 && !app.flow.isOpen(), "away it lets go");
    app.go(Place::Front);
    check(app.opened == 2 && app.told.empty(), "back it opens again without a word");
}

// Asleep or behind another app the system takes the camera, and may say so before it says where the
// app is. Nobody looks, so nobody is told.
void lostOutOfSight()
{
    App app;
    app.want();
    app.place = Place::Away;
    app.lose();
    check(!app.flow.isOpen() && app.told.empty(), "lost while away it says nothing");
    app.go(Place::Front);
    check(app.flow.isOpen(), "and is back with the app");
}

void lostInFront()
{
    App app;
    app.want();
    app.send(1);
    app.lose();
    check(app.opened == 2 && app.told.empty(), "one that ran starts again");
    app.lose();
    check(!app.flow.isOpen() && app.told == std::vector{Fault::Failed}, "one that never sent a picture is told");
    app.want();
    check(app.opened == 3 && app.flow.fault() == Fault::None, "asked for again it tries anew");
}

// Another lens than the one that ran: it gets a second try, then it is told.
void lostAfterSwap()
{
    App app;
    app.want();
    app.send(1);
    app.flow.swap();
    app.lost = app.flow.lost();
    app.lose();
    check(app.opened == 2 && app.told.empty(), "one swapped in is tried once more");
    app.lose();
    check(app.flow.fault() == Fault::Failed, "and only once");
}

// Who hears that the fault is gone may let go at once.
void letGoWhileTold()
{
    int opened = 0;
    int answers = 0;
    CameraFlow *asked = nullptr;
    CameraFlow flow({[&opened] { return ++opened > 1; }, [] { },
                     [&asked](Fault fault) {
                         if (fault == Fault::None) {
                             asked->drop();
                         }
                     }},
                    [] { return Place::Front; });
    asked = &flow;
    QObject::connect(&flow, &CameraFlow::answered, [&answers] { ++answers; });
    flow.want();
    settle();
    flow.want();
    settle();
    check(opened == 1 && answers == 1, "let go while told it asks no more");
}

void faults()
{
    App app;
    app.fits = false;
    app.want();
    check(app.flow.fault() == Fault::Missing && app.closed == 1, "none that fits");

    app.fits = true;
    app.want();
    app.flow.fail(Fault::Failed);
    check(!app.flow.isOpen() && app.flow.fault() == Fault::Failed, "its owner finds it unfit");
}

// What an earlier camera sends belongs to nobody.
void earlierOnes()
{
    App app;
    app.want();
    const auto picture = app.picture;
    const auto lost = app.lost;
    app.flow.swap();
    app.picture = app.flow.hear(What::Picture, [&app](int number) { app.pictures.push_back(number); });
    picture(1);
    lost();
    app.send(2);
    check(app.pictures == std::vector{2} && app.flow.isOpen(), "another took its place");

    app.picture(3);
    app.flow.drop();
    settle();
    check(app.pictures == std::vector{2}, "nothing more after it is let go");
}

// While Qt's event loop stands still, pictures must not pile up (1.9 GB in a minute asleep).
void waiting()
{
    App app;
    app.want();
    int words = 0;
    const auto word = app.flow.hear(What::Word, [&words] { ++words; });
    for (int i = 0; i < 100; ++i) {
        app.picture(i);
        word();
    }
    settle();
    check(int(app.pictures.size()) == CameraHold::MostWaiting, "only a few wait");
    check(words == 100, "a word is never dropped");
    app.send(200);
    check(app.pictures.back() == 200, "then they come again");
}

} // namespace

int main(int argc, char **argv)
{
    qputenv("QT_QPA_PLATFORM", "offscreen");
    const QGuiApplication app(argc, argv);
    openAndLetGo();
    outOfSight();
    lostOutOfSight();
    lostInFront();
    lostAfterSwap();
    letGoWhileTold();
    faults();
    earlierOnes();
    waiting();

    return failures == 0 ? 0 : 1;
}
