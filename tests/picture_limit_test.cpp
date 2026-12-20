// No more pictures are out than may be (src/picture_limit.h): waiting without a bound they took
// 1.9 GB in a minute asleep. Runs with the build: a failure fails it.
#include "picture_limit.h"

#include <atomic>
#include <cstdio>
#include <thread>
#include <vector>

using PhoneCamera::PictureLimit;

namespace {

int failures = 0;

void check(bool good, const char *what)
{
    if (!good) {
        std::fprintf(stderr, "FAIL picture_limit: %s\n", what);
        failures++;
    }
}

void noMoreThanMayBe()
{
    PictureLimit limit(3);
    int taken = 0;
    for (int i = 0; i < 1000; ++i) {
        taken += limit.take() ? 1 : 0;
    }
    check(taken == 3, "three, however often it is asked");

    limit.back();
    check(limit.take(), "one back, one more");
    check(!limit.take(), "and only one");
}

// The camera's thread takes, the page's and the screen's give back.
void fromAnyThread()
{
    constexpr int kMost = 4;
    PictureLimit limit(kMost);
    std::atomic<int> out{0};
    std::atomic<int> worst{0};
    std::vector<std::thread> threads;
    for (int t = 0; t < 8; ++t) {
        threads.emplace_back([&] {
            for (int i = 0; i < 20000; ++i) {
                if (!limit.take()) {
                    continue;
                }
                const int now = ++out;
                int seen = worst;
                while (now > seen && !worst.compare_exchange_weak(seen, now)) { }
                --out;
                limit.back();
            }
        });
    }
    for (std::thread &thread : threads) {
        thread.join();
    }
    check(worst <= kMost, "never more at once");

    int left = 0;
    while (limit.take()) {
        ++left;
    }
    check(left == kMost, "all came back");
}

} // namespace

int main()
{
    noMoreThanMayBe();
    fromAnyThread();

    return failures == 0 ? 0 : 1;
}
