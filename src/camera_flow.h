#pragma once

#include "camera_app.h"

#include <QObject>
#include <functional>
#include <memory>
#include <tuple>
#include <utility>

namespace PhoneCamera {

// When a page's camera is opened and let go, whatever the page does with it: it asks for the
// permission, lets go while the app is out of sight (camera_hold.h), takes the camera back after,
// and starts anew when the system took it. LiveCamera runs on it, and so does an app's camera of
// its own kind:
//
//   page ── want(), drop() ─► CameraFlow ── open(), close() ─► the camera, its owner's
//                                  ▲                                │
//                                  └── hear(), lost() ◄─────────────┘ on its threads
//
// Its owner declares it before the camera, so the camera goes first.
class CameraFlow : public QObject
{
    Q_OBJECT

public:
    // Denied: the person refused it. Missing: none that fits. Failed: it sends no picture.
    enum class Fault { None, Denied, Missing, Failed };

    // What its owner does.
    struct Steps {
        // Opens the camera; false without one.
        std::function<bool()> open;
        // Lets go of it, also of one that did not open.
        std::function<void()> close;
        // Another fault than before, or none any more.
        std::function<void(Fault)> tell;
    };
    // Where the app is; a test says it itself.
    using Where = std::function<CameraHold::Place()>;

    explicit CameraFlow(Steps steps, Where where = &CameraApp::place);

    // The page wants the camera; after a fault it tries anew.
    void want();
    void drop();
    // Open until close() was called.
    bool isOpen() const { return m_open; }
    Fault fault() const { return m_fault; }
    // The open camera cannot do what is needed: lets go of it and tells.
    void fail(Fault fault);

    // Its owner opens another camera in place of the open one: what that one still sends is dropped.
    void swap() { ++m_run; }

    // What a camera calls on its thread: `take` gets it on this one, unless another camera was
    // opened since or this one closed.
    enum class What {
        // It works. Past a few waiting they are dropped (CameraHold::MostWaiting).
        Picture,
        // Comes with each picture, and is dropped like one.
        Detail,
        // Rare, none is dropped.
        Word,
    };
    template<typename Take>
    auto hear(What what, Take take)
    {
        return [this, line = line(what), take = std::move(take)](auto &&...sent) {
            if (!admits(*line)) {
                return;
            }
            auto held = std::make_tuple(std::forward<decltype(sent)>(sent)...);
            pass(line, [take, held = std::move(held)]() mutable { std::apply(take, std::move(held)); });
        };
    }
    // The system took the camera, or it does not start.
    std::function<void()> lost();
    // The same, seen by its owner on this thread.
    void lose();

Q_SIGNALS:
    // The person answered, or had before.
    void answered(bool granted);

private:
    // From one camera's thread to this one.
    struct Line;
    std::shared_ptr<Line> line(What what) const;
    static bool admits(Line &line);
    void pass(const std::shared_ptr<Line> &line, std::function<void()> act);

    void ask();
    void hold();
    void start();
    void close();
    void setFault(Fault fault);

    Steps m_steps;
    Where m_where;
    Fault m_fault = Fault::None;
    bool m_wish = false;
    bool m_asking = false;
    bool m_granted = false;
    bool m_open = false;
    // A picture came since the start. One swapped in later is tried once more for it.
    bool m_sent = false;
    // Questions asked: an older one's late answer is ignored.
    int m_asks = 0;
    // Counts the cameras opened and closed.
    int m_run = 0;
};

} // namespace PhoneCamera
