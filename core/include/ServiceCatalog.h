#pragma once
#include <string>
#include <vector>

#include "AuthService.h"
#include "Service.h"
#include "Studio.h"

// Поля услуги, общие для всех моделей расчёта.
struct ServiceDetails {
    std::string name;
    std::string shortDescription;
    std::string fullDescription;
    std::string imageKey;
    int sortOrder = 0;
    SkillSet requiredSkills;
};

// Сервис-слой каталога: проверяет права и бизнес-правила, данные хранит Studio.
class ServiceCatalog {
public:
    ServiceCatalog(Studio& studio, AuthService& auth);

    // Любой вошедший пользователь
    std::vector<const Service*> activeServices() const;  // готовые к продаже, по порядку
    const Service& service(int id) const;                // отключённую услугу видит только админ
    double quotePrice(int serviceId, const ServiceParams& params, int clientId) const;

    // Только Permission::ManageCatalog
    std::vector<const Service*> allServices() const;
    int createHourlyService(const ServiceDetails& d, HourlyMode mode);
    int createPerTrackService(const ServiceDetails& d);
    int createFixedTariffService(const ServiceDetails& d, WizardTemplate tpl);
    void updateDetails(int serviceId, const ServiceDetails& d);
    void setActive(int serviceId, bool active);
    void removeService(int serviceId);
    int addTariff(int serviceId, const Tariff& t);
    void updateTariff(int serviceId, const Tariff& t);
    void removeTariff(int serviceId, int tariffId);

private:
    void requireLoggedIn() const;
    Service& mutableService(int id);

    Studio& studio_;
    AuthService& auth_;
};
