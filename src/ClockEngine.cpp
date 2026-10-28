#include "ClockEngine.h"

#include <algorithm>

namespace cc {

std::vector<Stage> TimeControl::stagesFor(int side) const {
    std::vector<Stage> out;
    if (stagesEnabled) {
        out = stages;
    } else {
        out.push_back(player[side]);
    }
    if (out.empty()) {
        Stage s;
        s.timeMs = 5 * 60 * 1000;
        out.push_back(s);
    }
    out.back().moves = 0;
    return out;
}

std::string TimeControl::validate() const {
    if (stagesEnabled) {
        if (stages.empty()) return "At least one stage is required.";
        for (size_t i = 0; i < stages.size(); ++i) {
            const Stage& s = stages[i];
            const std::string n = "Stage " + std::to_string(i + 1) + ": ";
            if (i + 1 < stages.size() && s.moves < 1) return n + "needs at least 1 move.";
            if ((i == 0 || stageTimeMode == StageTimeMode::Replace) && s.timeMs <= 0)
                return n + "time must be greater than zero.";
            if (s.timeMs < 0) return n + "time cannot be negative.";
            if (s.incrementMs < 0) return n + "increment cannot be negative.";
        }
    } else {
        for (int side = 0; side < 2; ++side) {
            const std::string n = std::string(side == 0 ? "White" : "Black") + ": ";
            if (player[side].timeMs <= 0) return n + "time must be greater than zero.";
            if (player[side].incrementMs < 0) return n + "increment cannot be negative.";
        }
    }
    return {};
}

void ClockEngine::reset(const TimeControl& tc) {
    for (int s = 0; s < 2; ++s) {
        stages_[s] = tc.stagesFor(s);
        base_[s] = stages_[s][0].timeMs;
        moves_[s] = 0;
    }
    mode_ = tc.stageTimeMode;
    state_ = State::Idle;
    stateBeforeFlag_ = State::Idle;
    active_ = White;
    flagged_ = -1;
    turnStart_ = 0;
    turnElapsed_ = 0;
}

int ClockEngine::stageIndexFor(int side, int movesDone) const {
    const auto& st = stages_[side];
    int idx = 0;
    int left = movesDone;
    while (idx + 1 < static_cast<int>(st.size()) && st[idx].moves > 0 && left >= st[idx].moves) {
        left -= st[idx].moves;
        ++idx;
    }
    return idx;
}

int64_t ClockEngine::effectiveElapsed(int64_t now) const {
    int64_t raw = turnElapsed_;
    if (state_ == State::Running) raw += now - turnStart_;
    const Stage& st = currentStage(active_);
    if (st.increment == IncrementType::Delay) raw = std::max<int64_t>(0, raw - st.incrementMs);
    return raw;
}

int64_t ClockEngine::remainingMs(int side, int64_t now) const {
    if (side != active_) return std::max<int64_t>(0, base_[side]);
    return std::max<int64_t>(0, base_[side] - effectiveElapsed(now));
}

void ClockEngine::flag(int side, int64_t now) {
    stateBeforeFlag_ = state_;
    if (state_ == State::Running) {
        turnElapsed_ += now - turnStart_;
        turnStart_ = now;
    }
    base_[side] = 0;
    if (side == active_) turnElapsed_ = 0;
    flagged_ = side;
    state_ = State::Finished;
}

bool ClockEngine::tick(int64_t now) {
    if (state_ != State::Running) return false;
    if (remainingMs(active_, now) <= 0) {
        flag(active_, now);
        return true;
    }
    return false;
}

bool ClockEngine::press(int64_t now) {
    if (state_ == State::Idle) {
        state_ = State::Running;
        turnStart_ = now;
        turnElapsed_ = 0;
        return true;
    }
    if (state_ != State::Running) return false;
    if (tick(now)) return false;  // the flag fell before the press

    const int s = active_;
    const Stage st = currentStage(s);
    const int64_t raw = turnElapsed_ + (now - turnStart_);
    switch (st.increment) {
    case IncrementType::Fischer:
        base_[s] = base_[s] - raw + st.incrementMs;
        break;
    case IncrementType::Bronstein:
        base_[s] = base_[s] - raw + std::min(raw, st.incrementMs);
        break;
    case IncrementType::Delay:
        base_[s] = base_[s] - std::max<int64_t>(0, raw - st.incrementMs);
        break;
    }

    const int before = stageIndexFor(s, moves_[s]);
    ++moves_[s];
    const int after = stageIndexFor(s, moves_[s]);
    for (int i = before + 1; i <= after; ++i) {
        base_[s] = (mode_ == StageTimeMode::Add) ? base_[s] + stages_[s][i].timeMs
                                                 : stages_[s][i].timeMs;
    }

    active_ = 1 - s;
    turnStart_ = now;
    turnElapsed_ = 0;
    return true;
}

bool ClockEngine::pause(int64_t now) {
    if (state_ != State::Running) return false;
    turnElapsed_ += now - turnStart_;
    state_ = State::Paused;
    return true;
}

bool ClockEngine::resume(int64_t now) {
    if (state_ != State::Paused) return false;
    turnStart_ = now;
    state_ = State::Running;
    return true;
}

bool ClockEngine::adjust(int side, int64_t delta, int64_t now) {
    if (state_ == State::Finished) {
        if (side != flagged_) {
            base_[side] = std::max<int64_t>(0, base_[side] + delta);
            return false;
        }
        base_[side] = std::max<int64_t>(0, base_[side] + delta);
        if (base_[side] > 0) {  // revive: a mistaken penalty was corrected
            state_ = (stateBeforeFlag_ == State::Idle) ? State::Idle : State::Paused;
            flagged_ = -1;
            turnElapsed_ = (side == active_) ? 0 : turnElapsed_;
        }
        return false;
    }
    base_[side] += delta;
    if (remainingMs(side, now) <= 0) {
        flag(side, now);
        return true;
    }
    return false;
}

}  // namespace cc
