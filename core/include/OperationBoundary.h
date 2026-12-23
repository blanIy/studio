#pragma once
#include <cstdio>
#include <concepts>
#include <format>
#include <system_error>
#include "Exceptions.h"
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <typeinfo>
#include <variant>
#include <utility>

namespace operation {

// Application callbacks: domain errors and concrete standard library failures.
// DomainError selects the expected project exception family (StudioException by default).
// Other exception families and failures of onError propagate to the caller.
template <typename DomainError = StudioException, typename Action, typename ErrorHandler>
    requires std::derived_from<DomainError, std::exception> &&
             (!std::same_as<DomainError, std::exception>) &&
             (!std::same_as<DomainError, std::runtime_error>) &&
             (!std::same_as<DomainError, std::logic_error>)
bool run(Action&& action, ErrorHandler&& onError) {
    try {
        std::forward<Action>(action)();
        return true;
    } catch (const DomainError& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::invalid_argument& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::domain_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::length_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::out_of_range& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::range_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::overflow_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::underflow_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::system_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::format_error& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_alloc& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_cast& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_typeid& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_exception& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_function_call& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_weak_ptr& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_optional_access& error) {
        std::forward<ErrorHandler>(onError)(error);
        return false;
    } catch (const std::bad_variant_access& error) {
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
