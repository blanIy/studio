#pragma once
#include <array>
#include <string_view>

// Знаменитые работы студии (демонстрационный раздел). Добавить артиста: новая строка в kArtists
// и +1 к размеру массива.
namespace portfolio {

struct Artist {
    std::string_view name;
    std::string_view genre;
    std::string_view work;
};

inline constexpr std::array<Artist, 4> kArtists{{
    { "Eminem", "хип-хоп", "Запись вокала, сведение и мастеринг" },
    { "Ваня Дмитриенко", "поп", "Запись вокала и аранжировка" },
    { "Егор Крид", "поп, хип-хоп", "Запись, продюсирование и сведение" },
    { "Kai Angel", "хип-хоп", "Запись вокала и мастеринг" },
}};

inline constexpr std::string_view kSectionTitle = "С кем мы работали";
inline constexpr std::string_view kSectionNote =
    "Избранные работы студии. Раздел демонстрационный: список артистов задаётся в коде (gui/theme/Portfolio.h).";

}  // namespace portfolio
