#pragma once
#include <filesystem>
#include "Studio.h"


void seedDemoData(Studio& studio);

// Демонстрационные учётные записи (клиенты и звукорежиссёры из seedDemoData). Пароль: kDemoPassword.
// Администратора пользователь создаёт сам при первом запуске.
inline constexpr const char* kDemoPassword = "Studio#2026";
void seedDemoAccounts(Studio& studio);

// Расширенный набор демо-данных для уже созданной базы: 10 клиентов, 4 звукорежиссёра, 3 продюсера, зал C,
// оборудование и склад запасных позиций, заказы с оплатой (прошлые и будущие сеансы), задания в работе.
// Повторный вызов ничего не добавляет (определяется по служебной почте первого клиента). Пароль всех учёток: kDemoPassword.
struct ExtendedSeedResult {
    bool added = false;   // false: данные уже были загружены раньше
    int clients = 0;
    int engineers = 0;
    int producers = 0;
    int orders = 0;       // оплаченных заказов
    int skipped = 0;      // позиций, которые не прошли проверки расписания
};
ExtendedSeedResult seedExtendedDemo(Studio& studio, const std::filesystem::path& mediaDir = "media");
