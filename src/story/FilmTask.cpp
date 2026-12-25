#include "story/FilmTask.h"

#include <algorithm>
#include <cmath>

namespace sd::story {

namespace {

constexpr double kFollows = 9.0;       // how fast the picture goes after the bar (1/s)
constexpr double kWorks = 5.0;         // Mash: the same, and only on: what somebody does with all their strength has no way back
constexpr double kThere = 0.985;       // the picture has caught up with a full bar
constexpr double kSlipsBack = 1.6;     // LetGo: a second of holding costs so much

}  // namespace

FilmTaskRun::FilmTaskRun(const FilmTask& task, double shotSeconds)
    : task_(task), shot_(std::max(shotSeconds, 0.05)), done_(task.kind == FilmTask::Kind::None) {}

bool FilmTaskRun::asks() const {
    if (done_) return false;
    return task_.kind != FilmTask::Kind::Moment || (!hit_ && share_ >= task_.from && share_ < task_.until);
}

void FilmTaskRun::follow(double dt) {
    if (task_.kind == FilmTask::Kind::Mash && task_.most >= 1.0) {
        // (no faster than it was acted, so it is a movement and not a jump with every press)
        const double left = std::max(0.0, full_ - share_);
        share_ += std::min(full_ >= 1.0 ? left : left * (1.0 - std::exp(-kWorks * dt)), dt / shot_);
        if (share_ >= 1.0 - 1e-9) share_ = 1.0, done_ = true;
        return;
    }
    share_ += (full_ - share_) * (1.0 - std::exp(-kFollows * dt));
    if (full_ >= 1.0 && share_ >= kThere) share_ = 1.0, done_ = true;
}

void FilmTaskRun::update(double dt, bool pressed, bool held) {
    if (done_) return;
    time_ += dt;
    switch (task_.kind) {
        case FilmTask::Kind::Mash: {
            if (full_ >= 1.0) break;   // (enough: it only has to be shown)
            const double room = task_.most < 1.0 ? std::max(0.0, 1.0 - full_ / task_.most) : 1.0;
            full_ = std::max(0.0, full_ - task_.falls * dt);
            if (pressed) full_ = std::min(1.0, full_ + room / std::max(task_.presses, 1.0));
            if (task_.most < 1.0 && time_ >= task_.seconds) done_ = true;
            break;
        }
        case FilmTask::Kind::Hold:
            if (full_ < 1.0) full_ = std::clamp(full_ + (held ? dt / task_.seconds : -task_.falls * dt), 0.0, 1.0);
            break;
        case FilmTask::Kind::LetGo:
            if (full_ < 1.0) full_ = std::clamp(full_ + (held ? -kSlipsBack * dt : dt / task_.seconds), 0.0, 1.0);
            break;
        case FilmTask::Kind::Moment: {
            if (asks() && pressed) hit_ = true;
            share_ += dt / shot_ * (asks() ? task_.slow : 1.0);
            full_ = hit_ ? 1.0 : std::clamp((share_ - task_.from) / std::max(task_.until - task_.from, 0.01), 0.0, 1.0);
            if (!hit_ && share_ >= task_.until) share_ = full_ = 0.0, ++misses_;
            if (share_ >= 1.0) share_ = 1.0, done_ = true;
            return;
        }
        case FilmTask::Kind::None: break;
    }
    if (!done_) follow(dt);
}

}  // namespace sd::story
