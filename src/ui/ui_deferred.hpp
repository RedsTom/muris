#pragma once

#include "lvgl.h"

#include <cstdint>
#include <functional>
#include <utility>

namespace ui {

/**
 * @brief Run a callback on a later LVGL timer tick.
 *
 * Use this before deleting or rebuilding widgets from an event callback so the
 * widgets that are handling the event are never destroyed while they are in use.
 * Multiple schedule() calls before the timer fires are coalesced into one run.
 */
class Deferred {
public:
    Deferred() = default;
    ~Deferred() { cancel(); }

    Deferred(const Deferred&) = delete;
    Deferred& operator=(const Deferred&) = delete;

    void schedule(std::function<void()> cb, uint32_t delay_ms = 30) {
        cb_ = std::move(cb);
        if (!timer_) {
            timer_ = lv_timer_create([](lv_timer_t* t) {
                auto* self = static_cast<Deferred*>(lv_timer_get_user_data(t));
                lv_timer_pause(t);
                auto cb = std::move(self->cb_);
                self->cb_ = nullptr;
                if (cb) cb();
            }, delay_ms, this);
        } else {
            lv_timer_set_period(timer_, delay_ms);
            lv_timer_reset(timer_);
            lv_timer_resume(timer_);
        }
    }

    void cancel() {
        cb_ = nullptr;
        if (timer_) {
            lv_timer_delete(timer_);
            timer_ = nullptr;
        }
    }

private:
    lv_timer_t* timer_ = nullptr;
    std::function<void()> cb_;
};

} // namespace ui
