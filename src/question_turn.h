#pragma once

#include <cstdint>

namespace PhoneCamera {

// When Android's question for a permission is over, told by the focus of the app's window: it goes
// as the question comes (also one Android refuses by itself) and is back with the answer.
//
//   focus  here ── gone ─────── here
//          asked   question     over
//
// Android may halt the app while the question is open: then no look sees the focus gone, and the
// time passed or the permission itself tells.
//
// No device and no clock, so it is tested (tests/question_turn_test.cpp).
class QuestionTurn
{
public:
    enum class Focus { Here, Gone };
    enum class Right { Missing, Granted };
    enum class Step { Wait, Over };

    // How often to look, and how long until a focus that never went means there was no question.
    static constexpr int kLookMs = 50;
    static constexpr int kQuestionMs = 3000;

    // One look, about every kLookMs; `passedMs` since the one before.
    Step look(Focus focus, Right right, int64_t passedMs)
    {
        if (focus == Focus::Gone) {
            m_asking = true;
            return Step::Wait;
        }
        if (m_asking || right == Right::Granted) {
            return Step::Over;
        }

        m_waitedMs += passedMs;

        return m_waitedMs < kQuestionMs ? Step::Wait : Step::Over;
    }

private:
    bool m_asking = false;
    int64_t m_waitedMs = 0;
};

} // namespace PhoneCamera
