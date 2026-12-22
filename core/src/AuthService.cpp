#include "AuthService.h"
#include "OperationBoundary.h"

#include <cstdio>
#include <algorithm>
#include <cctype>

#include "Exceptions.h"
#include "PasswordHasher.h"
#include "PasswordPolicy.h"
#include "Utils.h"

namespace {

    std::string toLowerAscii(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    void validateLoginOrThrow(const std::string& login) {
        const auto errors = PasswordPolicy::validateLogin(login);
        if (!errors.empty()) {
            std::string msg;
            for (std::size_t i = 0; i < errors.size(); ++i) {
                if (i > 0) msg += "; ";
                msg += errors[i];
            }
            throw ValidationException(msg);
        }
    }

    void validatePasswordOrThrow(const std::string& login,
        const std::string& password,
        const std::string& confirm) {
        auto violations = PasswordPolicy::validatePassword(login, password, confirm);
        if (!violations.empty()) {
            throw WeakPasswordException(std::move(violations));
        }
    }

}

AuthService::AuthService(Studio& studio) : studio_(studio) {}

bool AuthService::needsBootstrap() const {
    return studio_.users().findIf([](const User& u) { return u.getRole() == Role::ADMIN; }) == nullptr;
}

int AuthService::bootstrapAdmin(const std::string& login,
    const std::string& password,
    const std::string& confirm) {
    if (!needsBootstrap()) {
        throw ConstraintViolationException("администратор уже создан");
    }
    const std::string trimmedLogin = util::trim(login);
    validateLoginOrThrow(trimmedLogin);
    validatePasswordOrThrow(trimmedLogin, password, confirm);

    const std::string salt = PasswordHasher::generateSalt();
    const std::string hash = PasswordHasher::hash(password, salt);
    User admin(0, trimmedLogin, salt, hash, Role::ADMIN, 0);
    return studio_.registerUser(std::move(admin));
}

int AuthService::registerClientAccount(const std::string& login,
    const std::string& password,
    const std::string& confirm,
    Client clientData) {
    const std::string trimmedLogin = util::trim(login);
    validateLoginOrThrow(trimmedLogin);
    validatePasswordOrThrow(trimmedLogin, password, confirm);

    const int clientId = studio_.registerClient(std::move(clientData));
    try {
        const std::string salt = PasswordHasher::generateSalt();
        const std::string hash = PasswordHasher::hash(password, salt);
        User user(0, trimmedLogin, salt, hash, Role::CLIENT, clientId);
        return studio_.registerUser(std::move(user));
    }
    catch (...) {
        operation::cleanup([this, clientId]() {
            studio_.removeClient(clientId);
        }, "core/src/AuthService.cpp: best-effort operation failed; continuing without replacing the original result.\n");
        throw;
    }
}

int AuthService::createStaffAccount(const std::string& login,
    const std::string& password,
    Role role,
    int linkedPersonId) {
    require(Permission::ManageUsers);
    if (role == Role::CLIENT) {
        throw ValidationException("для создания клиента используйте регистрацию клиента");
    }
    const std::string trimmedLogin = util::trim(login);
    validateLoginOrThrow(trimmedLogin);
    validatePasswordOrThrow(trimmedLogin, password, password);

    const std::string salt = PasswordHasher::generateSalt();
    const std::string hash = PasswordHasher::hash(password, salt);
    User user(0, trimmedLogin, salt, hash, role, linkedPersonId);
    return studio_.registerUser(std::move(user));
}

const User& AuthService::login(const std::string& login, const std::string& password, const DateTime& now) {
    studio_.noteTime(now);
    const std::string needle = toLowerAscii(util::trim(login));
    const std::string shownLogin = needle.substr(0, 40);
    User* found = nullptr;
    for (auto& u : studio_.usersMutable()) {
        if (toLowerAscii(u.getLogin()) == needle) {
            found = &u;
            break;
        }
    }
    if (!found) {
        studio_.setActor("гость");
        studio_.audit(AuditCategory::ACCOUNT, "Неудачная попытка входа: неизвестный логин «" + shownLogin + "»");
        throw AuthenticationException();
    }
    if (found->isLocked(now)) {
        throw AccountLockedException(found->remainingLockMinutes(now));
    }
    if (!PasswordHasher::verify(password, found->getSalt(), found->getPasswordHash())) {
        found->registerFailure(now);
        studio_.setActor("гость");
        studio_.audit(AuditCategory::ACCOUNT, "Неудачная попытка входа: логин «" + found->getLogin() + "»");
        if (found->isLocked(now)) {
            studio_.audit(AuditCategory::ACCOUNT, "Учётная запись «" + found->getLogin() + "» временно заблокирована");
            throw AccountLockedException(found->remainingLockMinutes(now));
        }
        throw AuthenticationException();
    }
    found->resetFailures();
    currentUserId_ = found->getId();
    studio_.setActor(found->getLogin() + " (" + roleLabel(found->getRole()) + ")");
    studio_.audit(AuditCategory::ACCOUNT, "Вход в систему");
    return *found;
}

void AuthService::logout() {
    if (currentUserId_ != 0) studio_.audit(AuditCategory::ACCOUNT, "Выход из системы");
    currentUserId_ = 0;
    studio_.setActor("система");
}

void AuthService::require(Permission perm) const {
    const User* user = currentUser();
    if (!user) {
        throw PermissionDeniedException("требуется авторизация");
    }
    ::require(user->getRole(), perm);
}

void AuthService::changePassword(const std::string& oldPassword,
    const std::string& newPassword,
    const std::string& confirm) {
    if (!currentUser()) {
        throw PermissionDeniedException("требуется авторизация");
    }
    User& user = studio_.usersMutable().get(currentUserId_);
    if (!PasswordHasher::verify(oldPassword, user.getSalt(), user.getPasswordHash())) {
        throw AuthenticationException();
    }
    validatePasswordOrThrow(user.getLogin(), newPassword, confirm);
    const std::string salt = PasswordHasher::generateSalt();
    const std::string hash = PasswordHasher::hash(newPassword, salt);
    user.setCredentials(salt, hash);
    studio_.audit(AuditCategory::ACCOUNT, "Смена пароля");
}