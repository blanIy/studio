#include "PasswordPolicy.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>

namespace {

    std::string toLowerAscii(std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    // Спецсимвол: любой печатный знак препинания ASCII (! @ # $ % ^ & * - _ = + / . ? и т.д.)
    bool isSpecialChar(char c) {
        return std::ispunct(static_cast<unsigned char>(c)) != 0;
    }

    bool isCommonPassword(std::string_view password) {
        static constexpr std::array<std::string_view, 14> kCommon = {
            "12345678",   "123456789",  "1234567890", "qwerty123",
            "qwerty1234", "password",   "password1",  "password123",
            "admin123",   "admin1234",  "letmein1",   "welcome1",
            "iloveyou1",  "monkey123"
        };
        const std::string lower = toLowerAscii(password);
        return std::ranges::find(kCommon, lower) != kCommon.end();
    }

}

std::vector<std::string> PasswordPolicy::validateLogin(const std::string& login) {
    std::vector<std::string> errors;

    // Логин-email: например, gleb@mail.ru
    if (login.find('@') != std::string::npos) {
        if (login.size() < 6 || login.size() > 64) {
            errors.emplace_back("логин-email должен содержать от 6 до 64 символов");
        }
        const auto at = login.find('@');
        const bool singleAt = login.find('@', at + 1) == std::string::npos;
        const bool hasLocal = at > 0;
        const auto dot = login.find('.', at);
        const bool hasDomain = dot != std::string::npos && dot > at + 1 && dot + 1 < login.size();
        const bool validChars = std::ranges::all_of(login, [](unsigned char c) {
            return std::isalnum(c) || c == '@' || c == '.' || c == '_' || c == '-' || c == '+';
            });
        if (!singleAt || !hasLocal || !hasDomain) {
            errors.emplace_back("email-логин должен иметь вид имя@домен.зона");
        }
        if (!validChars) {
            errors.emplace_back("email-логин может содержать латинские буквы, цифры и знаки @ . _ - +");
        }
        return errors;
    }

    // Обычный логин: имя пользователя
    if (login.size() < 4 || login.size() > 20) {
        errors.emplace_back("логин должен содержать от 4 до 20 символов");
    }
    if (!login.empty() && std::isdigit(static_cast<unsigned char>(login.front()))) {
        errors.emplace_back("логин не должен начинаться с цифры");
    }
    const bool validChars = std::ranges::all_of(login, [](unsigned char c) {
        return std::isalnum(c) || c == '_';
        });
    if (!validChars) {
        errors.emplace_back("логин может содержать только латинские буквы, цифры и знак '_' (или быть адресом email)");
    }
    return errors;
}

std::vector<std::string> PasswordPolicy::validatePassword(const std::string& login,
    const std::string& password,
    const std::string& confirm) {
    std::vector<std::string> violations;

    if (password.size() < 8 || password.size() > 64) {
        violations.emplace_back("длина пароля должна быть от 8 до 64 символов");
    }

    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    bool hasSpecial = false;
    bool hasSpace = false;

    for (unsigned char uc : password) {
        if (std::isupper(uc)) hasUpper = true;
        else if (std::islower(uc)) hasLower = true;
        else if (std::isdigit(uc)) hasDigit = true;
        else if (std::isspace(uc)) hasSpace = true;
        else if (isSpecialChar(static_cast<char>(uc))) hasSpecial = true;
    }

    if (!hasUpper) {
        violations.emplace_back("пароль должен содержать хотя бы одну заглавную латинскую букву");
    }
    if (!hasLower) {
        violations.emplace_back("пароль должен содержать хотя бы одну строчную латинскую букву");
    }
    if (!hasDigit) {
        violations.emplace_back("пароль должен содержать хотя бы одну цифру");
    }
    if (!hasSpecial) {
        violations.emplace_back("пароль должен содержать хотя бы один спецсимвол (например, ! @ # $ % & * - _ + / .)");
    }
    if (hasSpace) {
        violations.emplace_back("пароль не должен содержать пробелы");
    }

    if (!login.empty()) {
        const std::string lowerPass = toLowerAscii(password);
        const std::string lowerLogin = toLowerAscii(login);
        if (lowerPass.find(lowerLogin) != std::string::npos) {
            violations.emplace_back("пароль не должен содержать логин");
        }
    }

    if (isCommonPassword(password)) {
        violations.emplace_back("пароль входит в список слишком простых и распространённых");
    }

    if (password != confirm) {
        violations.emplace_back("пароль и его подтверждение не совпадают");
    }

    return violations;
}

int PasswordPolicy::strengthScore(const std::string& password) {
    if (password.empty()) return 0;

    bool hasUpper = false;
    bool hasLower = false;
    bool hasDigit = false;
    bool hasSpecial = false;

    for (unsigned char uc : password) {
        if (std::isupper(uc)) hasUpper = true;
        else if (std::islower(uc)) hasLower = true;
        else if (std::isdigit(uc)) hasDigit = true;
        else if (isSpecialChar(static_cast<char>(uc))) hasSpecial = true;
    }

    int classes = 0;
    if (hasUpper) ++classes;
    if (hasLower) ++classes;
    if (hasDigit) ++classes;
    if (hasSpecial) ++classes;

    if (password.size() < 8 || isCommonPassword(password)) {
        return classes >= 2 ? 1 : 0;
    }

    int score = 1;
    if (classes >= 3) ++score;
    if (classes == 4) ++score;
    if (password.size() >= 12 && classes >= 3) ++score;

    return std::min(score, 4);
}