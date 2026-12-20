// When Android's question for a permission is over (src/question_turn.h). Built and run with
// the desktop app (CMakeLists.txt): a failure fails the build.
#include "question_turn.h"

#include <cstdio>

using namespace PhoneCamera;

namespace {

using Focus = QuestionTurn::Focus;
using Step = QuestionTurn::Step;
using Right = QuestionTurn::Right;

constexpr int kLooksWithoutQuestion = QuestionTurn::kQuestionMs / QuestionTurn::kLookMs;

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL question_turn: %s\n", what);
        failures++;
    }
}

// Whether every one of `looks` with this focus says to wait.
bool waits(QuestionTurn &turn, Focus focus, int looks)
{
    for (int n = 0; n < looks; n++) {
        if (turn.look(focus, Right::Missing, QuestionTurn::kLookMs) != Step::Wait) {
            return false;
        }
    }
    return true;
}

// The Pixel 4, 16.12.2026: the question comes a moment after it was asked for.
void overWithTheAnswer()
{
    QuestionTurn turn;
    check(waits(turn, Focus::Here, 4), "the question is not there yet");
    check(waits(turn, Focus::Gone, 3), "the question is there");
    check(turn.look(Focus::Here, Right::Missing, QuestionTurn::kLookMs) == Step::Over, "answered");
}

// The time without a question does not count while one is open.
void aPersonMayThinkLong()
{
    QuestionTurn turn;
    check(waits(turn, Focus::Gone, 10 * kLooksWithoutQuestion), "no end while it is open");
    check(turn.look(Focus::Here, Right::Missing, QuestionTurn::kLookMs) == Step::Over, "answered late");
}

void noQuestionNoWaitForEver()
{
    QuestionTurn turn;
    check(waits(turn, Focus::Here, kLooksWithoutQuestion - 1), "it may still come");
    check(turn.look(Focus::Here, Right::Missing, QuestionTurn::kLookMs) == Step::Over, "none came");
}

// The Pixel 4, 16.12.2026: Android halts the app while the question is open, so no look saw the
// focus gone, and a refusal was told 3 s after it.
void timeHaltedCounts()
{
    QuestionTurn turn;
    check(waits(turn, Focus::Here, 2), "the question is not there yet");
    check(turn.look(Focus::Here, Right::Missing, 4500) == Step::Over, "answered while the app was halted");
}

// A page being built stalls the looks for a moment: the question may still come.
void aStallIsNoAnswer()
{
    QuestionTurn turn;
    check(turn.look(Focus::Here, Right::Missing, 800) == Step::Wait, "only a stall");
}

void grantedIsOver()
{
    QuestionTurn turn;
    check(waits(turn, Focus::Here, 2), "the question is not there yet");
    check(turn.look(Focus::Gone, Right::Granted, 900) == Step::Wait, "the question is still in front");
    check(turn.look(Focus::Here, Right::Granted, QuestionTurn::kLookMs) == Step::Over, "granted");

    QuestionTurn halted;
    check(halted.look(Focus::Here, Right::Granted, 900) == Step::Over, "granted while the app was halted");
}

}

int main()
{
    overWithTheAnswer();
    aPersonMayThinkLong();
    noQuestionNoWaitForEver();
    timeHaltedCounts();
    aStallIsNoAnswer();
    grantedIsOver();
    return failures == 0 ? 0 : 1;
}
