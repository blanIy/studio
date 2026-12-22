#include "Sha256.h"

#include <string_view>
#include <array>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <vector>

namespace {

    constexpr std::uint32_t rotr(std::uint32_t x, std::uint32_t n) noexcept {
        return (x >> n) | (x << (32U - n));
    }

    bool isPrime(int n) noexcept {
        if (n < 2) return false;
        for (int d = 2; d * d <= n; ++d) {
            if (n % d == 0) return false;
        }
        return true;
    }

    // Вычисление первых 64 раундовых констант K[i] (дробная часть кубического корня простых чисел)
    std::array<std::uint32_t, 64> generateRoundConstants() {
        std::array<std::uint32_t, 64> k{};
        int count = 0;
        int candidate = 2;
        while (count < 64) {
            if (isPrime(candidate)) {
                const long double root = std::cbrt(static_cast<long double>(candidate));
                const long double frac = root - std::floor(root);
                k[static_cast<std::size_t>(count)] =
                    static_cast<std::uint32_t>(frac * 4294967296.0L);
                ++count;
            }
            ++candidate;
        }
        return k;
    }

    // Начальные значения состояния H0..H7 (дробная часть квадратного корня первых 8 простых чисел)
    std::array<std::uint32_t, 8> generateInitialState() {
        std::array<std::uint32_t, 8> h{};
        int count = 0;
        int candidate = 2;
        while (count < 8) {
            if (isPrime(candidate)) {
                const long double root = std::sqrt(static_cast<long double>(candidate));
                const long double frac = root - std::floor(root);
                h[static_cast<std::size_t>(count)] =
                    static_cast<std::uint32_t>(frac * 4294967296.0L);
                ++count;
            }
            ++candidate;
        }
        return h;
    }

}  // namespace

std::string sha256Hex(std::string_view data) {
    static const auto kTable = generateRoundConstants();
    std::array<std::uint32_t, 8> state = generateInitialState();

    // Подготовка буфера с дополнением (padding) по стандарту SHA-256
    std::vector<std::uint8_t> msg(data.begin(), data.end());
    const std::uint64_t bitLen = static_cast<std::uint64_t>(msg.size()) * 8ULL;

    msg.push_back(0x80U);
    while ((msg.size() % 64U) != 56U) {
        msg.push_back(0x00U);
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        msg.push_back(static_cast<std::uint8_t>((bitLen >> shift) & 0xFFULL));
    }

    // Обработка блоков по 512 бит (64 байта)
    std::array<std::uint32_t, 64> w{};
    for (std::size_t offset = 0; offset < msg.size(); offset += 64U) {
        for (std::size_t i = 0; i < 16U; ++i) {
            const std::size_t idx = offset + i * 4U;
            w[i] = (static_cast<std::uint32_t>(msg[idx]) << 24U) |
                (static_cast<std::uint32_t>(msg[idx + 1U]) << 16U) |
                (static_cast<std::uint32_t>(msg[idx + 2U]) << 8U) |
                static_cast<std::uint32_t>(msg[idx + 3U]);
        }
        for (std::size_t i = 16U; i < 64U; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15U], 7U) ^ rotr(w[i - 15U], 18U) ^ (w[i - 15U] >> 3U);
            const std::uint32_t s1 = rotr(w[i - 2U], 17U) ^ rotr(w[i - 2U], 19U) ^ (w[i - 2U] >> 10U);
            w[i] = w[i - 16U] + s0 + w[i - 7U] + s1;
        }

        std::uint32_t a = state[0];
        std::uint32_t b = state[1];
        std::uint32_t c = state[2];
        std::uint32_t d = state[3];
        std::uint32_t e = state[4];
        std::uint32_t f = state[5];
        std::uint32_t g = state[6];
        std::uint32_t h = state[7];

        for (std::size_t i = 0; i < 64U; ++i) {
            const std::uint32_t s1 = rotr(e, 6U) ^ rotr(e, 11U) ^ rotr(e, 25U);
            const std::uint32_t ch = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 = h + s1 + ch + kTable[i] + w[i];
            const std::uint32_t s0 = rotr(a, 2U) ^ rotr(a, 13U) ^ rotr(a, 22U);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = s0 + maj;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
        state[4] += e;
        state[5] += f;
        state[6] += g;
        state[7] += h;
    }

    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (std::uint32_t word : state) {
        oss << std::setw(8) << word;
    }
    return oss.str();
}