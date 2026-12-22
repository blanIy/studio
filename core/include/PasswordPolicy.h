#pragma once
#include <string_view>
#include <string>
#include <vector>

class PasswordPolicy {
public:
    static std::vector<std::string> validateLogin(const std::string& login);
    static std::vector<std::string> validatePassword(const std::string& login,
        const std::string& password,
        std::string_view confirm);
    static int strengthScore(const std::string& password);
};