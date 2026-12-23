#if defined(_MSC_VER) && !defined(_CRT_RAND_S)
#define _CRT_RAND_S
#endif

#include "PasswordHasher.h"

#include <cstddef>
#include <iomanip>
#include <random>
#include <cstdlib>
#include <limits>
#include <system_error>
#include <sstream>

#include "Sha256.h"

namespace {
#ifdef _MSC_VER
// CRT system randomness with an explicit error code, adapted to the standard URBG interface.
class SaltRandomSource {
public:
    using result_type = unsigned int;
    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return std::numeric_limits<result_type>::max(); }
    result_type operator()() const {
        result_type value = 0;
        if (const auto error = ::rand_s(&value); error != 0)
            throw std::system_error(error, std::generic_category(), "system random source failed");
        return value;
    }
};
#else
using SaltRandomSource = std::random_device;
#endif
}

std::string PasswordHasher::generateSalt() {
    SaltRandomSource rd;
    std::uniform_int_distribution<unsigned int> dist(0, 255);

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (int i = 0; i < 16; ++i) {
        oss << std::setw(2) << dist(rd);
    }
    return oss.str();
}

std::string PasswordHasher::hash(const std::string& password, const std::string& salt) {
    std::string h = sha256Hex(salt + password);
    for (int i = 0; i < 10000; ++i) {
        h = sha256Hex(h + salt);
    }
    return h;
}

bool PasswordHasher::verify(const std::string& password,
    const std::string& salt,
    const std::string& expectedHash) {
    const std::string actual = hash(password, salt);
    auto diff = static_cast<std::byte>(actual.size() ^ expectedHash.size());
    const std::size_t len = actual.size() < expectedHash.size() ? actual.size() : expectedHash.size();
    for (std::size_t i = 0; i < len; ++i) {
        diff |= static_cast<std::byte>(actual[i]) ^ static_cast<std::byte>(expectedHash[i]);
    }
    return diff == std::byte{0};
}