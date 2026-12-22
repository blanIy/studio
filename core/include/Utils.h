#pragma once
#include <stdexcept>
#include <charconv>
#include <array>
#include <utility>
#include <type_traits>
#include <limits>
#include <string_view>
#include <iosfwd>
#include <sstream>
#include <string>
#include <vector>

namespace util {

namespace record_detail {
template <typename T>
std::size_t sizeHint(const T& value) {
    if constexpr (std::is_integral_v<T>) return std::numeric_limits<T>::digits10 + 3;
    else return std::string_view(value).size();
}
template <typename T>
void append(std::string& out, const T& value) {
    if constexpr (std::is_integral_v<T>) {
        std::array<char, std::numeric_limits<T>::digits10 + 3> buffer{};
        const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), +value);
        if (result.ec != std::errc{}) throw std::length_error("integer record field overflow");
        out.append(buffer.data(), static_cast<std::size_t>(result.ptr - buffer.data()));
    } else {
        out.append(std::string_view(value));
    }
}
}  // namespace record_detail

// Append already-evaluated fields once; caller supplies the unchanged separators/escaping.
template <typename... Parts>
std::string buildRecord(const Parts&... parts) {
    std::string out;
    out.reserve((record_detail::sizeHint(parts) + ... + 0));
    (record_detail::append(out, parts), ...);
    return out;
}

std::string trim(std::string_view s);
std::string toLowerUtf8(const std::string& s);  // нижний регистр для ASCII и кириллицы (UTF-8)
std::size_t utf8Length(const std::string& s);  // число символов (кодовых точек) в строке UTF-8

// Формат записей файла: поля через '|', спецсимволы экранируются.
std::string escape(const std::string& s);
std::vector<std::string> splitRecord(const std::string& line);
std::vector<int> parseIntList(const std::string& s);  // "1,2,3"

template <typename Range>
std::string joinInts(const Range& r) {
    std::ostringstream out;
    bool first = true;
    for (int v : r) {
        if (!first) out << ',';
        out << v;
        first = false;
    }
    return out.str();
}

int parseInt(const std::string& s, const std::string& field = "число");
double parseDouble(const std::string& s, const std::string& field = "число");
bool parseBool(const std::string& s);

std::string num(double v);          // число для записи в файл
std::string formatMoney(double v);  // "123.45 BYN"

// Ввод: подсказка выводится только если читаем из std::cin.
std::string readLine(std::istream& is, const std::string& prompt);
int readInt(std::istream& is, const std::string& prompt);
double readDouble(std::istream& is, const std::string& prompt);

}  // namespace util
