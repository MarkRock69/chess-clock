// Plain-C++ tests for the clock engine (no Qt, no framework needed).
#include <cstdio>

#include "../src/ClockEngine.h"

using namespace cc;

static int g_fail = 0;
#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);            \
            ++g_fail;                                                      \
        }                                                                  \
    } while (0)

static TimeControl simple(int64_t timeMs, IncrementType t, int64_t incMs) {
    TimeControl tc;
    for (auto& p : tc.player) {
        p.timeMs = timeMs;
        p.increment = t;
        p.incrementMs = incMs;
    }
    return tc;
}

static Stage stage(int moves, int64_t timeMs, IncrementType t, int64_t incMs) {
    Stage s;
    s.moves = moves;
    s.timeMs = timeMs;
    s.increment = t;
    s.incrementMs = incMs;
    return s;
}

static void fischer() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Fischer, 2000));
    CHECK(e.state() == ClockEngine::State::Idle);
    CHECK(e.remainingMs(0, 123) == 60000);
    CHECK(e.press(0));  // starts white
    CHECK(e.state() == ClockEngine::State::Running);
    CHECK(e.remainingMs(0, 5000) == 55000);
    CHECK(e.press(5000));
    CHECK(e.remainingMs(0, 5000) == 57000);
    CHECK(e.active() == ClockEngine::Black);
    CHECK(e.remainingMs(1, 8000) == 57000);
    CHECK(e.press(8000));
    CHECK(e.remainingMs(1, 8000) == 59000);
    CHECK(e.moves(0) == 1 && e.moves(1) == 1);
}

static void bronstein() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Bronstein, 5000));
    e.press(0);
    e.press(3000);  // spent 3 s, returns 3 s
    CHECK(e.remainingMs(0, 3000) == 60000);
    e.press(11000);  // black spent 8 s, returns only 5 s
    CHECK(e.remainingMs(1, 11000) == 57000);
}

static void delay() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Delay, 5000));
    e.press(0);
    CHECK(e.remainingMs(0, 4000) == 60000);  // still inside the delay
    CHECK(e.remainingMs(0, 8000) == 57000);
    e.press(8000);
    CHECK(e.remainingMs(0, 8000) == 57000);
    e.press(10000);  // black spent 2 s: nothing lost
    CHECK(e.remainingMs(1, 10000) == 60000);
}

static void stagesAdd() {
    TimeControl tc;
    tc.stagesEnabled = true;
    tc.stages = {stage(2, 600000, IncrementType::Fischer, 0), stage(0, 300000, IncrementType::Fischer, 0)};
    ClockEngine e;
    e.reset(tc);
    e.press(0);
    e.press(1000);  // W1
    e.press(2000);  // B1
    CHECK(e.stageIndex(0) == 0);
    e.press(3000);  // W2 -> stage 2 starts for white
    CHECK(e.stageIndex(0) == 1);
    CHECK(e.stageIndex(1) == 0);
    CHECK(e.remainingMs(0, 3000) == 598000 + 300000);
    CHECK(e.stageCount(0) == 2);
}

static void stagesReplace() {
    TimeControl tc;
    tc.stagesEnabled = true;
    tc.stageTimeMode = StageTimeMode::Replace;
    tc.stages = {stage(2, 600000, IncrementType::Fischer, 0), stage(0, 300000, IncrementType::Fischer, 0)};
    ClockEngine e;
    e.reset(tc);
    e.press(0);
    e.press(1000);
    e.press(2000);
    e.press(3000);
    CHECK(e.remainingMs(0, 3000) == 300000);
}

static void stageSpecificIncrement() {
    TimeControl tc;
    tc.stagesEnabled = true;
    tc.stages = {stage(1, 600000, IncrementType::Fischer, 10000), stage(0, 300000, IncrementType::Fischer, 0)};
    ClockEngine e;
    e.reset(tc);
    e.press(0);
    e.press(1000);  // the move that ends stage 1 still earns stage 1's increment
    CHECK(e.remainingMs(0, 1000) == 600000 - 1000 + 10000 + 300000);
    // Next white move uses stage 2's (zero) increment.
    e.press(2000);
    e.press(5000);  // white spent 3 s
    CHECK(e.remainingMs(0, 5000) == 909000 - 3000);
}

static void stageTypeChange() {
    TimeControl tc;
    tc.stagesEnabled = true;
    tc.stages = {stage(1, 60000, IncrementType::Fischer, 0), stage(0, 0, IncrementType::Delay, 5000)};
    ClockEngine e;
    e.reset(tc);
    e.press(0);
    e.press(1000);  // white enters delay stage
    e.press(2000);  // black
    CHECK(e.remainingMs(0, 4000) == 59000);  // 2 s into a 5 s delay
    CHECK(e.remainingMs(0, 9000) == 59000 - 2000);
}

static void flagFall() {
    ClockEngine e;
    e.reset(simple(10000, IncrementType::Fischer, 0));
    e.press(0);
    CHECK(!e.tick(9999));
    CHECK(e.tick(10000));
    CHECK(e.state() == ClockEngine::State::Finished);
    CHECK(e.flagged() == 0);
    CHECK(e.remainingMs(0, 20000) == 0);
    CHECK(!e.press(20000));
}

static void flagOnPress() {
    ClockEngine e;
    e.reset(simple(10000, IncrementType::Fischer, 5000));
    e.press(0);
    CHECK(!e.press(10001));  // flag fell before the press registered
    CHECK(e.flagged() == 0);
}

static void pauseResume() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Fischer, 0));
    e.press(0);
    CHECK(e.pause(3000));
    CHECK(e.remainingMs(0, 10000) == 57000);
    CHECK(!e.press(10000));  // presses ignored while paused
    CHECK(e.resume(13000));
    e.press(15000);  // spent 3 s + 2 s
    CHECK(e.remainingMs(0, 15000) == 55000);
}

static void delayWithPause() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Delay, 5000));
    e.press(0);
    e.pause(3000);
    e.resume(100000);
    CHECK(e.remainingMs(0, 102000) == 60000);  // 3 + 2 = 5 s of delay used
    CHECK(e.remainingMs(0, 104000) == 58000);
}

static void penalties() {
    ClockEngine e;
    e.reset(simple(60000, IncrementType::Fischer, 0));
    CHECK(!e.adjust(1, -30000, 0));
    CHECK(e.remainingMs(1, 0) == 30000);
    CHECK(e.adjust(1, -40000, 0));  // drops below zero -> flag
    CHECK(e.state() == ClockEngine::State::Finished && e.flagged() == 1);
    CHECK(!e.adjust(1, 20000, 0));  // correct the mistake -> revived
    CHECK(e.flagged() == -1);
    CHECK(e.state() == ClockEngine::State::Idle);
    CHECK(e.remainingMs(1, 0) == 20000);

    e.reset(simple(60000, IncrementType::Fischer, 0));
    e.press(0);
    CHECK(!e.adjust(0, 30000, 1000));  // plus while running
    CHECK(e.remainingMs(0, 1000) == 60000 + 30000 - 1000);
    CHECK(e.adjust(0, -200000, 1000));
    CHECK(e.flagged() == 0);
    e.adjust(0, 10000, 1000);
    CHECK(e.state() == ClockEngine::State::Paused);
    CHECK(e.remainingMs(0, 5000) == 10000);
}

static void perPlayer() {
    TimeControl tc;
    tc.player[0] = stage(0, 300000, IncrementType::Fischer, 0);
    tc.player[1] = stage(0, 180000, IncrementType::Delay, 2000);
    ClockEngine e;
    e.reset(tc);
    CHECK(e.remainingMs(0, 0) == 300000);
    CHECK(e.remainingMs(1, 0) == 180000);
    CHECK(e.currentStage(1).increment == IncrementType::Delay);
    e.press(0);
    e.press(1000);
    CHECK(e.remainingMs(1, 2000) == 180000);  // inside black's 2 s delay
}

static void validation() {
    TimeControl tc;
    CHECK(tc.validate().empty());
    tc.player[0].timeMs = 0;
    CHECK(!tc.validate().empty());
    TimeControl s;
    s.stagesEnabled = true;
    CHECK(!s.validate().empty());  // no stages
    s.stages = {stage(0, 1000, IncrementType::Fischer, 0), stage(0, 1000, IncrementType::Fischer, 0)};
    CHECK(!s.validate().empty());  // first stage needs a move count
}

int main() {
    fischer();
    bronstein();
    delay();
    stagesAdd();
    stagesReplace();
    stageSpecificIncrement();
    stageTypeChange();
    flagFall();
    flagOnPress();
    pauseResume();
    delayWithPause();
    penalties();
    perPlayer();
    validation();
    if (g_fail == 0) std::printf("All engine tests passed.\n");
    return g_fail == 0 ? 0 : 1;
}
