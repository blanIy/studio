#pragma once
#include <format>
#include <stdexcept>
#include <string>
#include <vector>

// Иерархия исключений предметной области.
class StudioException : public std::runtime_error {
public:
    explicit StudioException(const std::string& msg) : std::runtime_error(msg) {}
};

class ValidationException : public StudioException {
public:
    explicit ValidationException(const std::string& m) : StudioException("Некорректные данные: " + m) {}
};

class NotFoundException : public StudioException {
public:
    NotFoundException(const std::string& entity, int id)
        : StudioException(std::format("{} с id={} не найден(а)", entity, std::to_string(id))) {
    }
};

class DuplicateIdException : public StudioException {
public:
    DuplicateIdException(const std::string& entity, int id)
        : StudioException(std::format("{} с id={} уже существует", entity, std::to_string(id))) {
    }
};

class ScheduleConflictException : public StudioException {
public:
    explicit ScheduleConflictException(const std::string& m) : StudioException("Конфликт расписания: " + m) {}
};

class EquipmentUnavailableException : public StudioException {
public:
    explicit EquipmentUnavailableException(const std::string& m) : StudioException("Оборудование недоступно: " + m) {}
};

class InvalidStatusTransitionException : public StudioException {
public:
    InvalidStatusTransitionException(const std::string& from, const std::string& to)
        : StudioException("Недопустимый переход статуса: " + from + " -> " + to) {
    }
};

class ConstraintViolationException : public StudioException {
public:
    explicit ConstraintViolationException(const std::string& m) : StudioException("Нарушено ограничение: " + m) {}
};

class FileException : public StudioException {
public:
    explicit FileException(const std::string& m) : StudioException("Ошибка файла: " + m) {}
};

class DataCorruptionException : public StudioException {
public:
    explicit DataCorruptionException(const std::string& m) : StudioException("Повреждённые данные: " + m) {}
};

// --- Исключения авторизации и прав доступа (Этап 1) ---

class AuthenticationException : public StudioException {
public:
    AuthenticationException() : StudioException("Неверный логин или пароль") {}
};

class AccountLockedException : public StudioException {
public:
    explicit AccountLockedException(long long minutesLeft)
        : StudioException(std::format("Учётная запись временно заблокирована. Повторите попытку через {} мин.", std::to_string(minutesLeft))) {
    }
};

class WeakPasswordException : public StudioException {
public:
    explicit WeakPasswordException(std::vector<std::string> violations)
        : StudioException(joinViolations(violations)), violations_(std::move(violations)) {
    }

    const std::vector<std::string>& violations() const noexcept { return violations_; }

private:
    static std::string joinViolations(const std::vector<std::string>& list) {
        std::string res = "Пароль не соответствует требованиям: ";
        for (std::size_t i = 0; i < list.size(); ++i) {
            if (i > 0) res += "; ";
            res += list[i];
        }
        return res;
    }

    std::vector<std::string> violations_;
};

class PermissionDeniedException : public StudioException {
public:
    explicit PermissionDeniedException(const std::string& operation = "")
        : StudioException(operation.empty() ? "Недостаточно прав для выполнения операции"
            : "Недостаточно прав для операции: " + operation) {
    }
};

// --- Исключения оплаты и заказов (этап 5) ---

class PaymentException : public StudioException {
public:
    explicit PaymentException(const std::string& m) : StudioException("Оплата не выполнена: " + m) {}
};
