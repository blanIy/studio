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

class OpaqueBoundaryException : public std::exception {
public:
    const char* what() const noexcept override { return "opaque callback error"; }
};

template <typename Error>
bool handlesStandardError() {
    bool handled = false;
    const bool success = operation::run([]() { throw Error(); }, [&handled](const std::exception& error) {
        handled = dynamic_cast<const Error*>(&error) != nullptr;
    });
    return !success && handled;
}

bool checkSupportedErrors() {
    const bool standard = handlesStandardError<std::bad_alloc>() && handlesStandardError<std::bad_cast>() &&
        handlesStandardError<std::bad_typeid>() && handlesStandardError<std::bad_exception>() &&
        handlesStandardError<std::bad_function_call>() && handlesStandardError<std::bad_weak_ptr>() &&
        handlesStandardError<std::bad_optional_access>() && handlesStandardError<std::bad_variant_access>();
    bool domainHandled = false;
    operation::run([]() { throw ValidationException("domain test"); }, [&domainHandled](const std::exception& error) {
        domainHandled = dynamic_cast<const ValidationException*>(&error) != nullptr;
    });
    bool systemHandled = false;
    operation::run([]() { throw std::system_error(std::make_error_code(std::errc::io_error)); },
        [&systemHandled](const std::exception& error) {
            const auto* system = dynamic_cast<const std::system_error*>(&error);
            systemHandled = system && system->code() == std::make_error_code(std::errc::io_error);
        });
    bool logicHandled = false;
    operation::run([]() { throw std::invalid_argument("test"); }, [&logicHandled](const std::exception&) { logicHandled = true; });
    bool opaquePropagated = false;
    try {
        operation::run([]() { throw OpaqueBoundaryException(); }, [](const std::exception&) { std::cerr << "unexpected handler invocation\n"; });
    } catch (const OpaqueBoundaryException&) {
        opaquePropagated = true;
    }
    return standard && domainHandled && systemHandled && logicHandled && opaquePropagated;
}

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
    if (operation::run<ActionError>([]() { throw ActionError(); }, [&derivedPreserved](const std::exception& error) {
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
        operation::run<ActionError>([]() { throw ActionError(); }, [](const std::exception&) { throw HandlerError(); });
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
    if (checkBoundaries() && checkSupportedErrors()) return 0;
    std::cerr << "Operation boundary regression\n";
    return 1;
}
