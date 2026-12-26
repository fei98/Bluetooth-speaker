#ifndef KNOB_LOGIC_H
#define KNOB_LOGIC_H

#include <stdint.h>

// Single-knob Gray-code decoder and button state machine for the clock.
// poll() is intended to be called once per millisecond.
struct KnobLogic {
    KnobLogic()
        : synced_(false),
          prev_ab_(0),
          quarter_steps_(0),
          raw_down_(false),
          pressed_(false),
          raw_change_ms_(0),
          press_start_ms_(0),
          long_sent_(false),
          click_count_(0),
          click_deadline_ms_(0),
          pending_rotation_(0) {}

    int poll(uint32_t ms, int ab, bool down, bool menu) {
        int event = 0;

        // Resolve debounce for the raw level that was already being tracked.
        // This lets a level that lasted a full 20 ms be recognized even if a
        // new edge arrives in this sample.
        if (raw_down_ != pressed_ && elapsed(ms, raw_change_ms_, 20u)) {
            pressed_ = raw_down_;
            if (pressed_) {
                press_start_ms_ = raw_change_ms_;
                long_sent_ = false;
            } else if (!long_sent_) {
                if (menu) {
                    click_count_ = 0;
                    event = 11;
                } else if (click_count_ < 2) {
                    ++click_count_;
                    // The 300 ms click window starts at the raw release edge.
                    click_deadline_ms_ = raw_change_ms_ + 300u;
                } else {
                    click_count_ = 0;
                    event = 13;
                }
            }
        }

        // Record the current raw button level and restart debounce on an edge.
        if (down != raw_down_) {
            raw_down_ = down;
            raw_change_ms_ = ms;
        }

        // A long press is measured from the raw press edge. It is accepted only
        // after the 20 ms debounce and the 2 s hold both complete, and only once.
        if (event == 0 && raw_down_ && pressed_ && !long_sent_ &&
            elapsed(ms, press_start_ms_, 2000u)) {
            long_sent_ = true;
            click_count_ = 0;
            event = 20;
        }

        // Pending clicks expire only when no press is active or debouncing.
        if (event == 0 && click_count_ > 0 && !raw_down_ && !pressed_ &&
            reached(ms, click_deadline_ms_)) {
            event = 10 + click_count_;
            click_count_ = 0;
        }

        // Decode one Gray-code edge. Rotation is ignored while the button is
        // held, but prev_ab_ is kept in sync so no motion is replayed later.
        int cur_ab = ab & 3;
        int rotation_event = 0;
        if (!synced_) {
            synced_ = true;
            prev_ab_ = cur_ab;
            quarter_steps_ = 0;
        } else if (down || pressed_) {
            prev_ab_ = cur_ab;
            quarter_steps_ = 0;
        } else if (cur_ab != prev_ab_) {
            int step = 0;
            if ((prev_ab_ == 3 && cur_ab == 1) ||
                (prev_ab_ == 1 && cur_ab == 0) ||
                (prev_ab_ == 0 && cur_ab == 2) ||
                (prev_ab_ == 2 && cur_ab == 3)) {
                step = 1;
            } else if ((prev_ab_ == 3 && cur_ab == 2) ||
                       (prev_ab_ == 2 && cur_ab == 0) ||
                       (prev_ab_ == 0 && cur_ab == 1) ||
                       (prev_ab_ == 1 && cur_ab == 3)) {
                step = -1;
            }

            prev_ab_ = cur_ab;
            if (step == 0) {
                // A two-bit jump is invalid: discard both it and partial turns.
                quarter_steps_ = 0;
            } else {
                quarter_steps_ += step;
                if (quarter_steps_ >= 4) {
                    quarter_steps_ = 0;
                    rotation_event = 1;
                } else if (quarter_steps_ <= -4) {
                    quarter_steps_ = 0;
                    rotation_event = -1;
                }
            }
        }

        // A rotation coinciding with a button event is returned on the next poll.
        if (rotation_event != 0) {
            if (event == 0) {
                event = rotation_event;
            } else if (rotation_event > 0) {
                ++pending_rotation_;
            } else {
                --pending_rotation_;
            }
        }
        if (event == 0 && pending_rotation_ != 0) {
            if (pending_rotation_ > 0) {
                event = 1;
                --pending_rotation_;
            } else {
                event = -1;
                ++pending_rotation_;
            }
        }

        return event;
    }

private:
    static bool elapsed(uint32_t now, uint32_t since, uint32_t span) {
        return (uint32_t)(now - since) >= span;
    }

    static bool reached(uint32_t now, uint32_t deadline) {
        return (uint32_t)(now - deadline) < 0x80000000u;
    }

    bool synced_;
    int prev_ab_;
    int quarter_steps_;
    bool raw_down_;
    bool pressed_;
    uint32_t raw_change_ms_;
    uint32_t press_start_ms_;
    bool long_sent_;
    int click_count_;
    uint32_t click_deadline_ms_;
    int pending_rotation_;
};

#endif
