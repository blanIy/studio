#include "Service.h"

#include <algorithm>
#include <cctype>
#include <ostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {

void requireText(const std::string& text, std::size_t maxLength, const char* what, bool allowEmpty) {
    if (!allowEmpty && text.empty()) throw ValidationException(std::string(what) + " не может быть пустым");
    if (util::utf8Length(text) > maxLength)
        throw ValidationException(std::string(what) + " не должно быть длиннее " + std::to_string(maxLength) + " символов");
}

bool validImageKey(const std::string& key) {
    return std::all_of(key.begin(), key.end(), [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-'; });
}

}  // namespace

std::string toString(WizardTemplate t) {
    switch (t) {
        case WizardTemplate::SLOT: return "SLOT";
        case WizardTemplate::PER_TRACK_ORDER: return "PER_TRACK_ORDER";
        case WizardTemplate::BRIEF: return "BRIEF";
        case WizardTemplate::RELEASE: return "RELEASE";
    }
    return "?";
}

std::string wizardLabel(WizardTemplate t) {
    switch (t) {
        case WizardTemplate::SLOT: return "Выбор времени";
        case WizardTemplate::PER_TRACK_ORDER: return "Заказ за трек";
        case WizardTemplate::BRIEF: return "Бриф";
        case WizardTemplate::RELEASE: return "Релиз";
    }
    return "?";
}

WizardTemplate wizardTemplateFromString(const std::string& s) {
    for (auto t : {WizardTemplate::SLOT, WizardTemplate::PER_TRACK_ORDER, WizardTemplate::BRIEF, WizardTemplate::RELEASE})
        if (toString(t) == s) return t;
    throw ValidationException("неизвестный шаблон мастера: " + s);
}

std::string toString(ServiceModel m) {
    switch (m) {
        case ServiceModel::HOURLY: return "HOURLY";
        case ServiceModel::PER_TRACK: return "PER_TRACK";
        case ServiceModel::FIXED: return "FIXED";
    }
    return "?";
}

ServiceModel serviceModelFromString(const std::string& s) {
    for (auto m : {ServiceModel::HOURLY, ServiceModel::PER_TRACK, ServiceModel::FIXED})
        if (toString(m) == s) return m;
    throw ValidationException("неизвестная модель услуги: " + s);
}

std::string toString(HourlyMode m) {
    return m == HourlyMode::RECORDING ? "RECORDING" : "RENTAL";
}

HourlyMode hourlyModeFromString(const std::string& s) {
    if (s == "RECORDING") return HourlyMode::RECORDING;
    if (s == "RENTAL") return HourlyMode::RENTAL;
    throw ValidationException("неизвестный режим почасовой услуги: " + s);
}

// ---------- Tariff ----------

void Tariff::validate() const {
    if (id < 0) throw ValidationException("id тарифа не может быть отрицательным");
    requireText(name, kMaxNameLength, "название тарифа", false);
    requireText(note, kMaxNoteLength, "примечание к тарифу", true);
    if (price <= 0.0) throw ValidationException("цена тарифа должна быть положительной");
    if (slotHours != 0.0 && (slotHours < Session::kMinHours || slotHours > Session::kMaxHours))
        throw ValidationException("длительность слота в тарифе должна быть от 0.5 до 12 часов");
    if (slotRoomId < 0) throw ValidationException("зал тарифа указан неверно");
    if (slotHours == 0.0 && slotRoomId != 0) throw ValidationException("зал указывается только для тарифа со слотом");
}

std::string Tariff::toRecord(int serviceId) const {
    return "TARIFF|" + std::to_string(serviceId) + "|" + std::to_string(id) + "|" + util::escape(name) + "|" +
           util::num(price) + "|" + util::escape(note) + "|" + util::num(slotHours) + "|" + std::to_string(slotRoomId);
}

Tariff Tariff::fromFields(const std::vector<std::string>& f, int& serviceId) {
    if (f.size() != 7) throw ValidationException("запись «TARIFF» должна содержать 7 полей");
    serviceId = util::parseInt(f[0], "id услуги");
    Tariff t;
    t.id = util::parseInt(f[1], "id тарифа");
    t.name = f[2];
    t.price = util::parseDouble(f[3], "цена");
    t.note = f[4];
    t.slotHours = util::parseDouble(f[5], "часы слота");
    t.slotRoomId = util::parseInt(f[6], "зал слота");
    if (t.id <= 0) throw ValidationException("id тарифа должен быть положительным");
    t.validate();
    return t;
}

// ---------- Service ----------

Service::Service(int id, std::string name, std::string shortDescription, std::string fullDescription,
                 std::string imageKey, WizardTemplate tpl, SkillSet skills, int sortOrder)
    : template_(tpl), requiredSkills_(skills) {
    setId(id);
    setName(std::move(name));
    setShortDescription(std::move(shortDescription));
    setFullDescription(std::move(fullDescription));
    setImageKey(std::move(imageKey));
    setSortOrder(sortOrder);
}

void Service::requireModelTemplate(ServiceModel m, WizardTemplate t) {
    const bool ok = (m == ServiceModel::HOURLY && t == WizardTemplate::SLOT) ||
                    (m == ServiceModel::PER_TRACK && t == WizardTemplate::PER_TRACK_ORDER) ||
                    (m == ServiceModel::FIXED && (t == WizardTemplate::BRIEF || t == WizardTemplate::RELEASE));
    if (!ok) throw ValidationException("шаблон мастера «" + wizardLabel(t) + "» не подходит модели расчёта услуги");
}

void Service::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void Service::setName(std::string name) {
    name = util::trim(name);
    requireText(name, kMaxNameLength, "название услуги", false);
    name_ = std::move(name);
}

void Service::setShortDescription(std::string text) {
    text = util::trim(text);
    requireText(text, kMaxShortLength, "краткое описание", false);
    shortDescription_ = std::move(text);
}

void Service::setFullDescription(std::string text) {
    text = util::trim(text);
    requireText(text, kMaxFullLength, "полное описание", true);
    fullDescription_ = std::move(text);
}

void Service::setImageKey(std::string key) {
    key = util::trim(key);
    if (util::utf8Length(key) > kMaxImageKeyLength || !validImageKey(key))
        throw ValidationException("ключ изображения: до 40 символов, латиница, цифры, «_» и «-»");
    imageKey_ = std::move(key);
}

void Service::setActive(bool active) {
    if (active && !isComplete()) throw ConstraintViolationException("нельзя включить услугу без тарифов");
    active_ = active;
}

void Service::setSortOrder(int order) {
    if (order < 0 || order > 9999) throw ValidationException("порядок услуги должен быть от 0 до 9999");
    sortOrder_ = order;
}

bool Service::isComplete() const {
    return !usesTariffs() || !tariffs_.empty();
}

const Tariff& Service::tariff(int tariffId) const {
    const auto it = std::find_if(tariffs_.begin(), tariffs_.end(), [&tariffId](const Tariff& t) { return t.id == tariffId; });
    if (it == tariffs_.end()) throw NotFoundException("Тариф", tariffId);
    return *it;
}

int Service::addTariff(Tariff t) {
    if (!usesTariffs()) throw ConstraintViolationException("у почасовой услуги нет тарифов: цена берётся у зала");
    if (tariffs_.size() >= kMaxTariffs) throw ConstraintViolationException("у услуги не может быть больше 12 тарифов");
    t.name = util::trim(t.name);
    t.note = util::trim(t.note);
    t.validate();
    if (model() != ServiceModel::FIXED && t.slotHours != 0.0)
        throw ValidationException("слот в тарифе допустим только у услуг с ценой за тариф целиком");
    const std::string lower = util::toLowerUtf8(t.name);
    for (const Tariff& x : tariffs_)
        if (util::toLowerUtf8(x.name) == lower) throw ValidationException("тариф с таким названием уже есть");
    int next = 1;
    for (const Tariff& x : tariffs_) next = std::max(next, x.id + 1);
    t.id = next;
    tariffs_.push_back(std::move(t));
    return next;
}

void Service::updateTariff(const Tariff& updated) {
    auto it = std::find_if(tariffs_.begin(), tariffs_.end(), [&updated](const Tariff& t) { return t.id == updated.id; });
    if (it == tariffs_.end()) throw NotFoundException("Тариф", updated.id);
    Tariff copy = updated;
    copy.name = util::trim(copy.name);
    copy.note = util::trim(copy.note);
    copy.validate();
    if (model() != ServiceModel::FIXED && copy.slotHours != 0.0)
        throw ValidationException("слот в тарифе допустим только у услуг с ценой за тариф целиком");
    const std::string lower = util::toLowerUtf8(copy.name);
    for (const Tariff& x : tariffs_)
        if (x.id != copy.id && util::toLowerUtf8(x.name) == lower)
            throw ValidationException("тариф с таким названием уже есть");
    *it = std::move(copy);
}

void Service::restoreTariff(Tariff t) {
    if (!usesTariffs()) throw ValidationException("у почасовой услуги не бывает тарифов");
    if (t.id <= 0) throw ValidationException("id тарифа должен быть положительным");
    t.validate();
    if (model() != ServiceModel::FIXED && t.slotHours != 0.0)
        throw ValidationException("слот в тарифе допустим только у услуг с ценой за тариф целиком");
    if (tariffs_.size() >= kMaxTariffs) throw ValidationException("у услуги не может быть больше 12 тарифов");
    const std::string lower = util::toLowerUtf8(t.name);
    for (const Tariff& x : tariffs_) {
        if (x.id == t.id) throw DuplicateIdException("Тариф", t.id);
        if (util::toLowerUtf8(x.name) == lower) throw ValidationException("тариф с таким названием уже есть");
    }
    tariffs_.push_back(std::move(t));
}

void Service::removeTariff(int tariffId) {
    const auto it = std::find_if(tariffs_.begin(), tariffs_.end(), [&tariffId](const Tariff& t) { return t.id == tariffId; });
    if (it == tariffs_.end()) throw NotFoundException("Тариф", tariffId);
    if (active_ && tariffs_.size() == 1)
        throw ConstraintViolationException("нельзя удалить последний тариф активной услуги: сначала отключите услугу");
    tariffs_.erase(it);
}

std::string Service::toRecord() const {
    return "SERVICE|" + std::to_string(id_) + "|" + util::escape(name_) + "|" + util::escape(shortDescription_) + "|" +
           util::escape(fullDescription_) + "|" + util::escape(imageKey_) + "|" + (active_ ? "1" : "0") + "|" +
           std::to_string(sortOrder_) + "|" + toString(template_) + "|" + std::to_string(requiredSkills_.bits()) + "|" +
           toString(model()) + "|" + extraField();
}

std::vector<std::string> Service::tariffRecords() const {
    std::vector<std::string> out;
    for (const Tariff& t : tariffs_) out.push_back(t.toRecord(id_));
    return out;
}

std::ostream& operator<<(std::ostream& os, const Service& s) {
    os << "[Услуга #" << s.getId() << "] " << s.getName() << (s.isActive() ? "" : " (отключена)") << " | "
       << wizardLabel(s.wizardTemplate()) << " | умения: " << s.requiredSkills().label();
    for (const Tariff& t : s.tariffs()) os << "\n    - " << t.name << ": " << util::formatMoney(t.price);
    return os;
}

std::unique_ptr<Service> serviceFromFields(const std::vector<std::string>& f) {
    if (f.size() != 11) throw ValidationException("запись «SERVICE» должна содержать 11 полей");
    const int id = util::parseInt(f[0], "id");
    if (id <= 0) throw ValidationException("id услуги должен быть положительным");
    const WizardTemplate tpl = wizardTemplateFromString(f[7]);
    const int bits = util::parseInt(f[8], "умения");
    if (bits < 0) throw ValidationException("набор умений не может быть отрицательным");
    const SkillSet skills = SkillSet::fromBits(static_cast<unsigned>(bits));
    const int order = util::parseInt(f[6], "порядок");
    const bool active = f[5] == "1";
    if (f[5] != "0" && f[5] != "1") throw ValidationException("флаг активности должен быть 0 или 1");
    std::unique_ptr<Service> s;
    switch (serviceModelFromString(f[9])) {
        case ServiceModel::HOURLY:
            s = std::make_unique<HourlyService>(id, f[1], f[2], f[3], f[4], hourlyModeFromString(f[10]), skills, order);
            break;
        case ServiceModel::PER_TRACK:
            s = std::make_unique<PerTrackService>(id, f[1], f[2], f[3], f[4], skills, order);
            break;
        case ServiceModel::FIXED:
            s = std::make_unique<FixedTariffService>(id, f[1], f[2], f[3], f[4], tpl, skills, order);
            break;
    }
    if (s->wizardTemplate() != tpl) throw ValidationException("шаблон мастера не соответствует модели услуги");
    s->active_ = active;  // активность проверяется после восстановления тарифов (Studio::restore)
    return s;
}

// ---------- HourlyService ----------

HourlyService::HourlyService(int id, std::string name, std::string shortDescription, std::string fullDescription,
                             std::string imageKey, HourlyMode mode, SkillSet skills, int sortOrder)
    : Service(id, std::move(name), std::move(shortDescription), std::move(fullDescription), std::move(imageKey),
              WizardTemplate::SLOT, skills, sortOrder),
      mode_(mode) {}

void HourlyService::validateParams(const ServiceParams& p) const {
    if (p.roomId <= 0) throw ValidationException("не выбран зал");
    if (p.hours < Session::kMinHours || p.hours > Session::kMaxHours)
        throw ValidationException("длительность должна быть от 0.5 до 12 часов");
    if (p.producerId != 0 && mode_ != HourlyMode::RECORDING)
        throw ValidationException("продюсер доступен только при записи");
    for (std::size_t i = 0; i < p.rentedEquipmentIds.size(); ++i)
        for (std::size_t j = i + 1; j < p.rentedEquipmentIds.size(); ++j)
            if (p.rentedEquipmentIds[i] == p.rentedEquipmentIds[j])
                throw ValidationException("одно и то же оборудование выбрано дважды");
}

double HourlyService::price(const ServiceParams& p, const PricingContext& ctx) const {
    validateParams(p);
    const double hourly = mode_ == HourlyMode::RECORDING ? ctx.roomRecordingRate + ctx.producerRate : ctx.roomRentalRate;
    return discountedPrice(hourly * p.hours + ctx.equipmentRentalSum, ctx.discountPercent);
}

std::optional<SessionType> HourlyService::slotType(const ServiceParams&) const {
    return mode_ == HourlyMode::RECORDING ? SessionType::RECORDING : SessionType::RENTAL;
}

double HourlyService::slotHours(const ServiceParams& p) const {
    return p.hours;
}

// ---------- PerTrackService ----------

PerTrackService::PerTrackService(int id, std::string name, std::string shortDescription, std::string fullDescription,
                                 std::string imageKey, SkillSet skills, int sortOrder)
    : Service(id, std::move(name), std::move(shortDescription), std::move(fullDescription), std::move(imageKey),
              WizardTemplate::PER_TRACK_ORDER, skills, sortOrder) {}

void PerTrackService::validateParams(const ServiceParams& p) const {
    tariff(p.tariffId);
    if (!p.rentedEquipmentIds.empty() || p.producerId != 0)
        throw ValidationException("оборудование и продюсер выбираются только при записи или аренде зала");
    if (p.tracksCount < 1 || p.tracksCount > kMaxTracks)
        throw ValidationException("число треков должно быть от 1 до " + std::to_string(kMaxTracks));
    if (!p.online && p.roomId <= 0) throw ValidationException("для сведения в студии нужно выбрать зал");
}

double PerTrackService::price(const ServiceParams& p, const PricingContext& ctx) const {
    validateParams(p);
    return discountedPrice(tariff(p.tariffId).price * p.tracksCount, ctx.discountPercent);
}

std::optional<SessionType> PerTrackService::slotType(const ServiceParams& p) const {
    if (p.online) return std::nullopt;
    return SessionType::MIXING;
}

double PerTrackService::slotHours(const ServiceParams& p) const {
    return p.online ? 0.0 : kSlotHoursPerTrack * p.tracksCount;
}

// ---------- FixedTariffService ----------

FixedTariffService::FixedTariffService(int id, std::string name, std::string shortDescription,
                                       std::string fullDescription, std::string imageKey, WizardTemplate tpl,
                                       SkillSet skills, int sortOrder)
    : Service(id, std::move(name), std::move(shortDescription), std::move(fullDescription), std::move(imageKey),
              (requireModelTemplate(ServiceModel::FIXED, tpl), tpl), skills, sortOrder) {}

void FixedTariffService::validateParams(const ServiceParams& p) const {
    const Tariff& t = tariff(p.tariffId);
    if (!p.rentedEquipmentIds.empty() || p.producerId != 0)
        throw ValidationException("оборудование и продюсер выбираются только при записи или аренде зала");
    if (t.slotHours > 0.0 && t.slotRoomId == 0 && p.roomId <= 0) throw ValidationException("не выбран зал для слота");
    if (t.slotHours > 0.0 && t.slotRoomId != 0 && p.roomId != 0 && p.roomId != t.slotRoomId)
        throw ValidationException("слот этого тарифа возможен только в зале, указанном в тарифе");
}

double FixedTariffService::price(const ServiceParams& p, const PricingContext& ctx) const {
    validateParams(p);
    return discountedPrice(tariff(p.tariffId).price, ctx.discountPercent);
}

std::optional<SessionType> FixedTariffService::slotType(const ServiceParams& p) const {
    if (tariff(p.tariffId).slotHours > 0.0) return SessionType::RECORDING;
    return std::nullopt;
}

double FixedTariffService::slotHours(const ServiceParams& p) const {
    return tariff(p.tariffId).slotHours;
}
