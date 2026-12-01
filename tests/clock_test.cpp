#include "clock.hpp"
#include <iostream>

int main() {
    VirtualClock c;
    c.anchor = 1000;
    if (c.ticks(1100) != 1100) return 1;
    c.set(1100, 10);
    if (c.ticks(1100) != 1100 || c.ticks(1200) != 2100) return 2;
    c.set(1200, 1);
    if (c.ticks(1200) != 2100 || c.ticks(1300) != 2200) return 3;
    c.set(1300, 1000);
    if (c.rate != 100 || c.ticks(1310) != 3200) return 4;
    c.set(1310, -5);
    if (c.rate != 1 || c.ticks(1320) != 3210) return 5;
    std::cout << "Virtual clock tests passed\n";
}
