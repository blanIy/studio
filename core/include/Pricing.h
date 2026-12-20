#pragma once
#include <string>
#include <vector>

// Общие правила денег: один способ округления и скидки для сессий и каталога.
double roundMoney(double value);                                  // до 0.01
double discountedPrice(double sum, double discountPercent);       // скидка в процентах, итог округлён до 0.01

// Что нужно знать об окружении, чтобы посчитать цену позиции каталога.
// Собирает Studio::pricingContext, сама услуга зал или клиента не ищет.
struct PricingContext {
    double roomRecordingRate = 0.0;  // цена часа записи выбранного зала
    double roomRentalRate = 0.0;     // цена часа аренды выбранного зала
    double producerRate = 0.0;       // доплата за час при выбранном продюсере (0, если продюсера нет)
    double equipmentRentalSum = 0.0; // аренда выбранного оборудования (входит в итог до скидки)
    double discountPercent = 0.0;    // скидка клиента
};

// Выбор клиента в мастере заказа.
struct ServiceParams {
    int tariffId = 0;        // для услуг с тарифами
    int roomId = 0;          // для услуг со слотом
    int producerId = 0;      // необязательная опция записи
    double hours = 0.0;      // для почасовых услуг
    int tracksCount = 0;     // для услуг «за трек»
    bool online = false;     // сведение без слота (позиция уходит в очередь заказов)
    std::vector<int> rentedEquipmentIds;  // аренда оборудования при записи или аренде зала
};
