#include "Utils.h"

#include <cmath>
#include <locale>
#include <format>
#include <cstddef>
#include <string_view>
#include <cstdio>
#include <stdexcept>
#include <cctype>
#include <iomanip>
#include <iostream>

#include "Exceptions.h"

namespace util {

std::string trim(std::string_view s) {
    const char* ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return "";
    const auto e = s.find_last_not_of(ws);
    return std::string(s.substr(b, e - b + 1));
}

// Приведение к нижнему регистру с учётом кириллицы (русский, белорусский, украинский алфавиты).
std::string toLowerUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<std::byte>(s[i]);
        if (c < std::byte{0x80}) {
            out.push_back(static_cast<char>(std::tolower(std::to_integer<unsigned char>(c))));
            ++i;
        } else if ((c & std::byte{0xE0}) == std::byte{0xC0} && i + 1 < s.size()) {
            unsigned cp = ((std::to_integer<unsigned>(c) & 0x1Fu) << 6) |
                          (std::to_integer<unsigned>(static_cast<std::byte>(s[i + 1])) & 0x3Fu);
            if (cp >= 0x410 && cp <= 0x42F) cp += 32;        // А-Я -> а-я
            else if (cp >= 0x400 && cp <= 0x40F) cp += 80;   // Ё, Ў, І и др. -> ё, ў, і
            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
            out.push_back(static_cast<char>(0x80 | (cp & 0x3Fu)));
            i += 2;
        } else {
            out.push_back(static_cast<char>(c));
            ++i;
        }
    }
    return out;
}

std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += R"(\\)";
        else if (c == '|') out += "\\p";
        else if (c == '\n') out += "\\n";
        else if (c != '\r') out += c;
    }
    return out;
}

std::vector<std::string> splitRecord(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    std::size_t i = 0;
    while (i < line.size()) {
        const char c = line[i++];
        if (c == '\\' && i < line.size()) {
            const char n = line[i++];
            if (n == 'p') cur += '|';
            else if (n == 'n') cur += '\n';
            else cur += n;
        } else if (c == '|') {
            fields.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    fields.push_back(cur);
    return fields;
}

std::vector<int> parseIntList(const std::string& s) {
    std::vector<int> out;
    std::string t = trim(s);
    if (t.empty()) return out;
    std::stringstream ss(t);
    std::string item;
    while (std::getline(ss, item, ',')) out.push_back(parseInt(item, "идентификатор"));
    return out;
}

int parseInt(const std::string& s, const std::string& field) {
    const std::string t = trim(s);
    try {
        std::size_t pos = 0;
        const int v = std::stoi(t, &pos);
        if (pos == t.size()) return v;
    } catch (const std::invalid_argument&) {
        throw ValidationException("поле «" + field + "» должно быть целым числом");
    } catch (const std::out_of_range&) {
        throw ValidationException("поле «" + field + "» должно быть целым числом");
    }
    throw ValidationException("поле «" + field + "» должно быть целым числом");
}

double parseDouble(const std::string& s, const std::string& field) {
    std::string t = trim(s);
    for (char& c : t)
        if (c == ',') c = '.';
    try {
        std::size_t pos = 0;
        const double v = std::stod(t, &pos);
        if (pos == t.size()) return v;
    } catch (const std::invalid_argument&) {
        throw ValidationException("поле «" + field + "» должно быть числом");
    } catch (const std::out_of_range&) {
        throw ValidationException("поле «" + field + "» должно быть числом");
    }
    throw ValidationException("поле «" + field + "» должно быть числом");
}

bool parseBool(const std::string& s) {
    const std::string t = trim(s);
    if (t == "1" || t == "true") return true;
    if (t == "0" || t == "false") return false;
    throw ValidationException("ожидалось логическое значение 0/1");
}

std::string num(double v) {
    std::ostringstream o;
    o << std::setprecision(10) << v;
    return o.str();
}

std::string formatMoney(double v) {
    if (!std::isfinite(v)) {
        // MSVC streams distinguish -nan(ind); preserve that legacy spelling.
        std::ostringstream special;
        special << v;
        return std::format("{} BYN", special.str());
    }
    return std::format(std::locale(), "{:.2Lf} BYN", v);
}

std::string readLine(std::istream& is, const std::string& prompt) {
    if (&is == &std::cin) std::cout << prompt << ": " << std::flush;
    std::string s;
    if (!std::getline(is, s)) throw ValidationException("ввод прерван");
    return trim(s);
}

int readInt(std::istream& is, const std::string& prompt) { return parseInt(readLine(is, prompt), prompt); }
double readDouble(std::istream& is, const std::string& prompt) { return parseDouble(readLine(is, prompt), prompt); }

std::size_t utf8Length(const std::string& s) {
    std::size_t n = 0;
    for (char raw : s) {
        const auto ch = static_cast<std::byte>(raw);
        if ((ch & std::byte{0xC0}) != std::byte{0x80}) ++n;  // байты-продолжения 10xxxxxx не считаются
    }
    return n;
}

}  // namespace util
