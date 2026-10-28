// Chess clock engine: pure C++17, no Qt. All times are in milliseconds and the
// caller supplies a monotonic "now" so the logic is deterministic and testable.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace cc {

enum class IncrementType { Fischer, Bronstein, Delay };
enum class StageTimeMode { Add, Replace };

struct Stage {
    int moves = 0;                 // moves each player makes in this stage; 0 = rest of the game
    int64_t timeMs = 0;            // stage 1: starting time; later stages: added (or replacing) time
    IncrementType increment = IncrementType::Fischer;
    int64_t incrementMs = 0;
};

struct TimeControl {
    std::string name;
    std::string description;
    bool stagesEnabled = false;
    StageTimeMode stageTimeMode = StageTimeMode::Add;
    std::vector<Stage> stages;     // shared by both players, used when stagesEnabled
    std::array<Stage, 2> player;   // [0] = White, [1] = Black, used when !stagesEnabled

    TimeControl() {
        for (auto& p : player) {
            p.timeMs = 10 * 60 * 1000;
            p.incrementMs = 5 * 1000;
        }
    }

    // The stage list a given side plays by (last stage always has moves == 0).
    std::vector<Stage> stagesFor(int side) const;
    // Empty string when valid, otherwise a human-readable problem.
    std::string validate() const;
};

class ClockEngine {
public:
    enum class State { Idle, Running, Paused, Finished };
    static constexpr int White = 0;
    static constexpr int Black = 1;

    ClockEngine() { reset(TimeControl{}); }

    void reset(const TimeControl& tc);

    State state() const { return state_; }
    int active() const { return active_; }     // side whose clock runs (White while Idle)
    int flagged() const { return flagged_; }   // side that ran out of time, or -1

    bool press(int64_t now);    // first call starts the game, later calls register a move
    bool pause(int64_t now);
    bool resume(int64_t now);
    bool tick(int64_t now);     // true if a flag fell during this call

    // Add (positive) or remove (negative) time. Returns true if this flagged the side.
    // Adding time to a flagged side that ends up above zero revives the game (paused).
    bool adjust(int side, int64_t deltaMs, int64_t now);

    int64_t remainingMs(int side, int64_t now) const;
    int moves(int side) const { return moves_[side]; }          // completed moves
    int stageIndex(int side) const { return stageIndexFor(side, moves_[side]); }
    int stageCount(int side) const { return static_cast<int>(stages_[side].size()); }
    const Stage& currentStage(int side) const { return stages_[side][stageIndex(side)]; }

private:
    int stageIndexFor(int side, int movesDone) const;
    int64_t effectiveElapsed(int64_t now) const;
    void flag(int side, int64_t now);

    std::array<std::vector<Stage>, 2> stages_;
    std::array<int64_t, 2> base_{{0, 0}};
    std::array<int, 2> moves_{{0, 0}};
    StageTimeMode mode_ = StageTimeMode::Add;
    State state_ = State::Idle;
    State stateBeforeFlag_ = State::Idle;
    int active_ = White;
    int flagged_ = -1;
    int64_t turnStart_ = 0;     // when the current running stretch began
    int64_t turnElapsed_ = 0;   // raw time already spent this turn before turnStart_ (pauses)
};

}  // namespace cc
