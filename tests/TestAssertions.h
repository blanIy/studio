#pragma once
#include <cmath>
#include <cassert>

namespace testsupport {
inline bool near(double a, double b) { return std::fabs(a - b) < 0.005; }
template <typename Ex, typename Fn>
void expectThrows(Fn&& fn) {
    bool caught = false;
    try {
        fn();
    }
    catch (const Ex&) {
        caught = true;
    }
    assert(caught);
}
}  // namespace testsupport
