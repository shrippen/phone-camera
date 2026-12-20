#include "permission.h"

#ifdef Q_OS_ANDROID
#include "question_turn.h"

#include <QElapsedTimer>
#include <QJniArray>
#include <QJniObject>

namespace PhoneCamera {

namespace {

// Ours alone: Qt lets the answer to a number it does not know pass.
constexpr jint kRequest = 0x4b43;

QuestionTurn::Focus focus()
{
    const QJniObject activity = QNativeInterface::QAndroidApplication::context();

    return activity.callMethod<jboolean>("hasWindowFocus") ? QuestionTurn::Focus::Here : QuestionTurn::Focus::Gone;
}

QElapsedTimer started()
{
    QElapsedTimer timer;
    timer.start();

    return timer;
}

} // namespace

void askAndroid(QObject *context, const QStringList &names, std::function<bool()> granted,
                std::function<void(bool)> done)
{
    // Looks itself: Qt's own signals of the app going to the back come late or not at all here.
    auto *look = new QTimer(context);
    QObject::connect(look, &QTimer::timeout, look, [look, granted, done, turn = QuestionTurn(),
                                                 since = started()]() mutable {
        const auto right = granted() ? QuestionTurn::Right::Granted : QuestionTurn::Right::Missing;
        if (turn.look(focus(), right, since.restart()) == QuestionTurn::Step::Wait) {
            return;
        }

        look->stop();
        look->deleteLater();
        // Read again: it may have come between the two looks above.
        done(granted());
    });
    look->start(QuestionTurn::kLookMs);

    QNativeInterface::QAndroidApplication::runOnAndroidMainThread([names] {
        const QJniObject activity = QNativeInterface::QAndroidApplication::context();
        activity.callMethod<void>("requestPermissions", QJniArray<QString>(names), kRequest);
    });
}

} // namespace PhoneCamera

#endif
