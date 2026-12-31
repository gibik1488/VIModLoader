#pragma once
#include <chrono>
#include <cstdio>
#include <mutex>

namespace convert {

// Keep a single snapshot independent of the UI. The manager can report a
// long archive read even while no worker has finished another model.
class Progress {
public:
    using Clock = std::chrono::steady_clock;
    using Time = Clock::time_point;
    static constexpr auto interval = std::chrono::seconds(10);
    static constexpr auto patience = std::chrono::seconds(180);

    void update(bool reading, unsigned done, unsigned total, unsigned failed, const char* name,
                Time now = Clock::now()) {
        std::lock_guard<std::mutex> hold(lock_);
        if (!active_) start_ = now, next_ = now + interval;
        active_ = true;
        last_ = now;
        reading_ = reading;
        done_ = done;
        total_ = total;
        failed_ = failed;
        std::snprintf(name_, sizeof name_, "%s", name);
    }
    void end() {
        std::lock_guard<std::mutex> hold(lock_);
        active_ = false;
    }
    bool waiting(Time now = Clock::now()) {
        std::lock_guard<std::mutex> hold(lock_);
        return active_ && now - last_ < patience;
    }
    bool report(char* out, size_t capacity, Time now = Clock::now()) {
        std::lock_guard<std::mutex> hold(lock_);
        if (!active_ || now < next_) return false;
        next_ = now + interval;
        const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_);
        const auto idle = std::chrono::duration_cast<std::chrono::seconds>(now - last_);
        std::snprintf(out, capacity, "%s%s: %s, %u/%u models, %u failed, %lld s elapsed, %lld s since progress",
                      idle >= patience ? "Warning: conversion stalled, still waiting. " : "",
                      reading_ ? "Reading archive" : "Converting", name_, done_, total_, failed_,
                      static_cast<long long>(elapsed.count()), static_cast<long long>(idle.count()));
        return true;
    }
private:
    std::mutex lock_;
    Time start_{}, next_{}, last_{};
    bool active_ = false, reading_ = true;
    unsigned done_ = 0, total_ = 0, failed_ = 0;
    char name_[128]{};
};

inline Progress progress;
}
