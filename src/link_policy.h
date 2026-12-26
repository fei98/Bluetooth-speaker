#pragma once
#include <stdint.h>

struct ReconnectPlan {
    uint32_t due = 0;
    uint8_t attempts = 0;
    bool active = false;
    void arm(uint32_t now) {
        active = true;
        attempts = 0;
        due = now + 1800;
    }
    void linked() {
        active = false;
        attempts = 0;
    }
    void disconnected(uint32_t now, bool established, bool abnormal) {
        // A failed outgoing attempt may also report a normal disconnect.
        if (established) {
            linked();
            if (abnormal) arm(now);
        }
    }
    bool take(uint32_t now) {
        if (!active || int32_t(now - due) < 0) return false;
        static const uint32_t waits[] = {9500, 18000, 32000, 0};
        due = now + waits[attempts++];
        active = attempts < 4;
        return true;
    }
};
