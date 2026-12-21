#include "ServiceCatalog.h"

#include <algorithm>

#include "Exceptions.h"
#include "Permissions.h"
#include "Utils.h"

ServiceCatalog::ServiceCatalog(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

void ServiceCatalog::requireLoggedIn() const {
    if (auth_.currentUser() == nullptr) throw PermissionDeniedException("требуется авторизация");
}

Service& ServiceCatalog::mutableService(int id) {
    return *studio_.servicesMutable().get(id);
}

std::vector<const Service*> ServiceCatalog::activeServices() const {
    requireLoggedIn();
    std::vector<const Service*> out;
    for (const auto& s : studio_.services())
        if (s->isSellable()) out.push_back(s.get());
    std::sort(out.begin(), out.end(), [](const Service* a, const Service* b) {
        return a->getSortOrder() != b->getSortOrder() ? a->getSortOrder() < b->getSortOrder() : a->getId() < b->getId();
    });
    return out;
}

std::vector<const Service*> ServiceCatalog::allServices() const {
    auth_.require(Permission::ManageCatalog);
    std::vector<const Service*> out;
    for (const auto& s : studio_.services()) out.push_back(s.get());
    std::sort(out.begin(), out.end(), [](const Service* a, const Service* b) {
        return a->getSortOrder() != b->getSortOrder() ? a->getSortOrder() < b->getSortOrder() : a->getId() < b->getId();
    });
    return out;
}

const Service& ServiceCatalog::service(int id) const {
    requireLoggedIn();
    const Service& s = *studio_.services().get(id);
    if (!s.isSellable() && !can(auth_.currentUser()->getRole(), Permission::ManageCatalog))
        throw PermissionDeniedException("услуга недоступна");
    return s;
}

double ServiceCatalog::quotePrice(int serviceId, const ServiceParams& params, int clientId) const {
    const Service& s = service(serviceId);
    return s.price(params, studio_.pricingContext(clientId, params));
}

int ServiceCatalog::createHourlyService(const ServiceDetails& d, HourlyMode mode) {
    auth_.require(Permission::ManageCatalog);
    return studio_.addService(std::make_unique<HourlyService>(0, d.name, d.shortDescription, d.fullDescription,
                                                              d.imageKey, mode, d.requiredSkills, d.sortOrder));
}

int ServiceCatalog::createPerTrackService(const ServiceDetails& d) {
    auth_.require(Permission::ManageCatalog);
    return studio_.addService(std::make_unique<PerTrackService>(0, d.name, d.shortDescription, d.fullDescription,
                                                                d.imageKey, d.requiredSkills, d.sortOrder));
}

int ServiceCatalog::createFixedTariffService(const ServiceDetails& d, WizardTemplate tpl) {
    auth_.require(Permission::ManageCatalog);
    return studio_.addService(std::make_unique<FixedTariffService>(0, d.name, d.shortDescription, d.fullDescription,
                                                                   d.imageKey, tpl, d.requiredSkills, d.sortOrder));
}

void ServiceCatalog::updateDetails(int serviceId, const ServiceDetails& d) {
    auth_.require(Permission::ManageCatalog);
    Service& s = mutableService(serviceId);
    if (studio_.serviceNameTaken(d.name, serviceId)) throw ValidationException("услуга с таким названием уже есть");
    // Сначала проверяем всё на копиях значений: частичное применение недопустимо.
    const std::string oldName = s.getName();
    const std::string oldShort = s.getShortDescription();
    const std::string oldFull = s.getFullDescription();
    const std::string oldKey = s.getImageKey();
    const int oldOrder = s.getSortOrder();
    const SkillSet oldSkills = s.requiredSkills();
    try {
        s.setName(d.name);
        s.setShortDescription(d.shortDescription);
        s.setFullDescription(d.fullDescription);
        s.setImageKey(d.imageKey);
        s.setSortOrder(d.sortOrder);
        s.setRequiredSkills(d.requiredSkills);
        studio_.audit(AuditCategory::CATALOG, "Изменено описание услуги #" + std::to_string(serviceId) + " «" + s.getName() + "»");
    }
    catch (...) {
        s.setName(oldName);
        s.setShortDescription(oldShort);
        s.setFullDescription(oldFull);
        s.setImageKey(oldKey);
        s.setSortOrder(oldOrder);
        s.setRequiredSkills(oldSkills);
        throw;
    }
}

void ServiceCatalog::setActive(int serviceId, bool active) {
    auth_.require(Permission::ManageCatalog);
    Service& s = mutableService(serviceId);
    s.setActive(active);
    studio_.audit(AuditCategory::CATALOG, std::string(active ? "Включена" : "Отключена") + " услуга #" +
                                              std::to_string(serviceId) + " «" + s.getName() + "»");
}

void ServiceCatalog::removeService(int serviceId) {
    auth_.require(Permission::ManageCatalog);
    studio_.removeService(serviceId);
}

int ServiceCatalog::addTariff(int serviceId, const Tariff& t) {
    auth_.require(Permission::ManageCatalog);
    Service& s = mutableService(serviceId);
    studio_.checkTariffRoom(t);
    const int id = s.addTariff(t);
    studio_.audit(AuditCategory::CATALOG, "Услуга «" + s.getName() + "»: добавлен тариф «" + t.name + "» " + util::formatMoney(t.price));
    return id;
}

void ServiceCatalog::updateTariff(int serviceId, const Tariff& t) {
    auth_.require(Permission::ManageCatalog);
    Service& s = mutableService(serviceId);
    studio_.checkTariffRoom(t);
    s.updateTariff(t);
    studio_.audit(AuditCategory::CATALOG, "Услуга «" + s.getName() + "»: изменён тариф «" + t.name + "», цена " + util::formatMoney(t.price));
}

void ServiceCatalog::removeTariff(int serviceId, int tariffId) {
    auth_.require(Permission::ManageCatalog);
    Service& s = mutableService(serviceId);
    s.tariff(tariffId);
    if (studio_.tariffInUse(serviceId, tariffId))
        throw ConstraintViolationException("по тарифу есть заказы: его нельзя удалить");
    const std::string tariffName = s.tariff(tariffId).name;
    s.removeTariff(tariffId);
    studio_.audit(AuditCategory::CATALOG, "Услуга «" + s.getName() + "»: удалён тариф «" + tariffName + "»");
}
