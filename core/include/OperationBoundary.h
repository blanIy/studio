#pragma once
#include <cstdio>
#include <exception>
#include <utility>

namespace operation {

// One application boundary for arbitrary actions. Handler failures still propagate.
template <typename Action, typename ErrorHandler>
bool run(Action&& action, ErrorHandler&& onError) {
    try {
        std::forward<Action>(action)();
        return true;
    } catch (const std::exception& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    }
}

// Compensations must continue after any failure without replacing the original exception.
template <typename Action>
void cleanup(Action&& action, const char* diagnostic) noexcept {
    try {
        std::forward<Action>(action)();
    } catch (...) {
        std::fputs(diagnostic, stderr);
    }
}

}  // namespace operation
