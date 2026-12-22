#include "User.h"

#include <format>
#include <algorithm>
#include <cctype>
#include <iostream>

#include "Exceptions.h"
#include "PasswordPolicy.h"
#include "Utils.h"

namespace {

    bool isHexOfLength(const std::string& s, std::size_t len) {
        if (s.size() != len) return false;
        return std::ranges::all_of(s, [](unsigned char c) {
            return std::isxdigit(c) != 0;
            });
    }

}

std::string toString(Role r) {
    switch (r) {
        using enum Role;
    case ADMIN: return "ADMIN";
    case ENGINEER: return "ENGINEER";
    case CLIENT: return "CLIENT";
    }
    return "?";
}

std::string roleLabel(Role r) {
    switch (r) {
        using enum Role;
    case ADMIN: return "Администратор";
    case ENGINEER: return "Звукорежиссёр";
    case CLIENT: return "Клиент";
    }
    return "?";
}

Role roleFromString(const std::string& s) {
    using enum Role;
    for (auto r : { ADMIN, ENGINEER, CLIENT }) {
        if (toString(r) == s) return r;
    }
    throw ValidationException("неизвестная роль пользователя: " + s);
}

User::User(int id, const std::string& login, const std::string& salt, const std::string& passwordHash, Role role, int linkedPersonId, LoginSecurityState security)
    : login_(util::trim(login)),
    salt_(util::trim(salt)),
    passwordHash_(util::trim(passwordHash)),
    role_(role),
    linkedPersonId_(linkedPersonId),
    failedAttempts_(security.failedAttempts),
    lockedUntilMinutes_(security.lockedUntilMinutes) {
    setId(id);
    if (const auto loginErrors = PasswordPolicy::validateLogin(login_); !loginErrors.empty()) {
        throw ValidationException(loginErrors.front());
    }
    if (!isHexOfLength(salt_, 32)) {
        throw ValidationException("соль должна состоять из 32 hex-символов");
    }
    if (!isHexOfLength(passwordHash_, 64)) {
        throw ValidationException("хэш пароля должен состоять из 64 hex-символов");
    }
    if (role_ == Role::ADMIN && linkedPersonId_ != 0) {
        throw ValidationException("для администратора linkedPersonId должен быть равен 0");
    }
    if ((role_ == Role::CLIENT || role_ == Role::ENGINEER) && linkedPersonId_ <= 0) {
        throw ValidationException("для клиента и звукорежиссёра должен быть указан linkedPersonId > 0");
    }
    if (failedAttempts_ < 0) {
        throw ValidationException("счётчик неудачных попыток не может быть отрицательным");
    }
    if (lockedUntilMinutes_ < 0) {
        throw ValidationException("время блокировки не может быть отрицательным");
    }
}

void User::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void User::setCredentials(std::string salt, std::string passwordHash) {
    salt = util::trim(salt);
    passwordHash = util::trim(passwordHash);
    if (!isHexOfLength(salt, 32)) {
        throw ValidationException("соль должна состоять из 32 hex-символов");
    }
    if (!isHexOfLength(passwordHash, 64)) {
        throw ValidationException("хэш пароля должен состоять из 64 hex-символов");
    }
    salt_ = std::move(salt);
    passwordHash_ = std::move(passwordHash);
}

bool User::isLocked(const DateTime& now) const {
    return lockedUntilMinutes_ > 0 && now.toMinutes() < lockedUntilMinutes_;
}

long long User::remainingLockMinutes(const DateTime& now) const {
    if (!isLocked(now)) return 0;
    return lockedUntilMinutes_ - now.toMinutes();
}

void User::registerFailure(const DateTime& now) {
    if (lockedUntilMinutes_ > 0 && now.toMinutes() >= lockedUntilMinutes_) {
        failedAttempts_ = 0;
        lockedUntilMinutes_ = 0;
    }
    ++failedAttempts_;
    if (failedAttempts_ >= kMaxFailedAttempts) {
        lockedUntilMinutes_ = now.toMinutes() + kLockDurationMinutes;
    }
}

void User::resetFailures() {
    failedAttempts_ = 0;
    lockedUntilMinutes_ = 0;
}

std::string User::toRecord() const {
    return util::buildRecord(
        "USER|",
        id_,
        "|",
        util::escape(login_),
        "|",
        salt_,
        "|",
        passwordHash_,
        "|",
        toString(role_),
        "|",
        linkedPersonId_,
        "|",
        failedAttempts_,
        "|",
        lockedUntilMinutes_);
}

User User::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 8) throw ValidationException("запись «USER» должна содержать 8 полей");
    const int id = util::parseInt(f[0], "id");
    const Role role = roleFromString(f[4]);
    const int linkedId = util::parseInt(f[5], "linkedPersonId");
    const int failed = util::parseInt(f[6], "failedAttempts");
    long long lockedUntil = 0;
    try {
        std::size_t pos = 0;
        const std::string t = util::trim(f[7]);
        lockedUntil = std::stoll(t, &pos);
        if (pos != t.size()) throw std::invalid_argument("extra");
    }
    catch (const std::exception&) {
        throw ValidationException("поле «lockedUntil» должно быть целым числом");
    }
    return User(id, f[1], f[2], f[3], role, linkedId, LoginSecurityState{failed, lockedUntil});
}

std::ostream& User::writeTo(std::ostream& os) const {
    const auto& u = *this;
    os << "[Пользователь #" << u.getId() << "] " << u.getLogin() << " | роль: " << roleLabel(u.getRole());
    if (u.getLinkedPersonId() > 0) {
        os << " | профиль #" << u.getLinkedPersonId();
    }
    if (u.getLockedUntilMinutes() > 0) {
        os << " | блокировка до " << DateTime::fromMinutes(u.getLockedUntilMinutes());
    }
    return os;
}