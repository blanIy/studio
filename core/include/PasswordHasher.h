#pragma once
#include <string>

class PasswordHasher {
public:
    static std::string generateSalt();
    static std::string hash(const std::string& password, const std::string& salt);
    static bool verify(const std::string& password, const std::string& salt, const std::string& expectedHash);
};