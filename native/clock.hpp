#pragma once
#include <algorithm>
#include <cmath>

// The caller serializes access and supplies monotonic real clock ticks.
struct VirtualClock {
    double rate = 1.0;
    long long anchor = 0;
    double offset = 0.0;

    double delta(long long real) const {
        return offset + static_cast<double>(real - anchor) * (rate - 1.0);
    }
    void set(long long real, double next) {
        offset = delta(real);
        anchor = real;
        rate = std::clamp(next, 1.0, 100.0);
    }
    long long ticks(long long real) const {
        return real + static_cast<long long>(delta(real));
    }
};
