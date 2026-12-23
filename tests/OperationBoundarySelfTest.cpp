#include "OperationBoundary.h"

#include <iostream>
#include <stdexcept>

namespace {
class ActionError : public std::runtime_error {
public:
    ActionError() : std::runtime_error("action") {}
};

class HandlerError : public std::runtime_error {
public:
    HandlerError() : std::runtime_error("handler") {}
};

[[noreturn]] void failWithCompensation() {
    try {
        throw ActionError();
    } catch (const ActionError&) {
        operation::cleanup([]() { throw HandlerError(); }, "expected secondary cleanup failure\n");
        throw;
    }
}

bool checkBoundaries() {
    int actions = 0;
    int errors = 0;
    if (!operation::run([&actions]() { ++actions; }, [&errors](const std::exception&) { ++errors; })) return false;
    if (actions != 1 || errors != 0) return false;

    bool derivedPreserved = false;
    if (operation::run([]() { throw ActionError(); }, [&derivedPreserved](const std::exception& error) {
        derivedPreserved = dynamic_cast<const ActionError*>(&error) != nullptr;
    })) return false;
    if (!derivedPreserved) return false;

    bool foreignPropagated = false;
    try {
        operation::run([]() { throw 7; }, [&errors](const std::exception&) { ++errors; });
    } catch (int value) {
        foreignPropagated = value == 7;
    }
    if (!foreignPropagated || errors != 0) return false;

    bool handlerPropagated = false;
    try {
        operation::run([]() { throw ActionError(); }, [](const std::exception&) { throw HandlerError(); });
    } catch (const HandlerError&) {
        handlerPropagated = true;
    }
    if (!handlerPropagated) return false;

    operation::cleanup([&actions]() { ++actions; }, "unexpected cleanup failure\n");
    operation::cleanup([]() { throw ActionError(); }, "expected cleanup failure (standard)\n");
    operation::cleanup([]() { throw 9; }, "expected cleanup failure (foreign)\n");
    bool originalPreserved = false;
    try {
        failWithCompensation();
    } catch (const ActionError&) {
        originalPreserved = true;
    }
    return originalPreserved && actions == 2;
}
}

int main() {
    if (checkBoundaries()) return 0;
    std::cerr << "Operation boundary regression\n";
    return 1;
}
