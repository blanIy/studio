#pragma once
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Pricing.h"
#include "Session.h"
#include "Skills.h"

// Шаблон мастера заказа (какие шаги видит клиент).
enum class WizardTemplate { SLOT, PER_TRACK_ORDER, BRIEF, RELEASE };
// Модель расчёта цены (определяет наследника Service).
enum class ServiceModel { HOURLY, PER_TRACK, FIXED };
// Для почасовой услуги: чьи цены берём у зала.
enum class HourlyMode { RECORDING, RENTAL };

std::string toString(WizardTemplate t);
std::string wizardLabel(WizardTemplate t);
WizardTemplate wizardTemplateFromString(const std::string& s);
std::string toString(ServiceModel m);
ServiceModel serviceModelFromString(const std::string& s);
std::string toString(HourlyMode m);
HourlyMode hourlyModeFromString(const std::string& s);

// Тариф услуги. Для услуги «Трек под ключ» тариф может включать слот в зале (slotHours > 0).
struct Tariff {
    static constexpr std::size_t kMaxNameLength = 60;
    static constexpr std::size_t kMaxNoteLength = 200;

    int id = 0;
    std::string name;
    double price = 0.0;       // BYN: за трек или целиком (зависит от модели услуги)
    std::string note;
    double slotHours = 0.0;   // 0 = без слота, иначе 0.5..12
    int slotRoomId = 0;       // 0 = зал выбирает клиент

    void validate() const;    // ValidationException
    std::string toRecord(int serviceId) const;
    static Tariff fromFields(const std::vector<std::string>& f, int& serviceId);
    bool operator==(const Tariff& o) const { return id == o.id; }
};

// Услуга каталога. Наследники различаются моделью расчёта цены (а не конкретной услугой),
// поэтому администратор может добавлять новые услуги без нового кода.
struct ServicePosition { int id; int sortOrder; };

// Полиморфный контракт расчёта; метаданные и тарифы остаются в Service.
class ServicePricing {
public:
    virtual ~ServicePricing() = default;
    // Полиморфный интерфейс по модели расчёта
    virtual ServiceModel model() const = 0;
    virtual bool usesTariffs() const = 0;
    // Проверка выбора клиента (ValidationException / NotFoundException)
    virtual void validateParams(const ServiceParams& p) const = 0;
    // Итоговая цена позиции со скидкой, округлена до 0.01
    virtual double price(const ServiceParams& p, const PricingContext& ctx) const = 0;
    // Нужен ли слот в расписании; nullopt для услуг без слота
    virtual std::optional<SessionType> slotType(const ServiceParams& p) const = 0;
    virtual double slotHours(const ServiceParams& p) const = 0;
    virtual std::string extraField() const { return ""; }

};

class Service : public ServicePricing {
public:
    static constexpr std::size_t kMaxNameLength = 80;
    static constexpr std::size_t kMaxShortLength = 200;
    static constexpr std::size_t kMaxFullLength = 2000;
    static constexpr std::size_t kMaxImageKeyLength = 40;
    static constexpr std::size_t kMaxTariffs = 12;

    ~Service() override = default;
    Service(const Service&) = delete;
    Service& operator=(const Service&) = delete;

    int getId() const { return id_; }
    const std::string& getName() const { return name_; }
    const std::string& getShortDescription() const { return shortDescription_; }
    const std::string& getFullDescription() const { return fullDescription_; }
    const std::string& getImageKey() const { return imageKey_; }
    bool isActive() const { return active_; }
    int getSortOrder() const { return sortOrder_; }
    WizardTemplate wizardTemplate() const { return template_; }
    const SkillSet& requiredSkills() const { return requiredSkills_; }
    const std::vector<Tariff>& tariffs() const { return tariffs_; }
    const Tariff& tariff(int tariffId) const;  // NotFoundException

    void setId(int id);
    void setName(std::string name);
    void setShortDescription(std::string text);
    void setFullDescription(std::string text);
    void setImageKey(std::string key);  // латиница, цифры, «_» и «-»
    void setActive(bool active);        // активировать можно только готовую к продаже услугу
    void setSortOrder(int order);
    void setRequiredSkills(SkillSet skills) { requiredSkills_ = skills; }

    int addTariff(Tariff t);  // id назначается внутри услуги; возвращает id
    void updateTariff(const Tariff& t);
    void removeTariff(int tariffId);
    void restoreTariff(Tariff t);  // при загрузке из файла: id сохраняется

    // Можно ли продавать: активна и (почасовая или есть хотя бы один тариф)
    bool isSellable() const { return active_ && isComplete(); }
    bool isComplete() const;


    std::string toRecord() const;
    std::vector<std::string> tariffRecords() const;

protected:
    Service(ServicePosition position, std::string name, std::string shortDescription, std::string fullDescription, std::string imageKey, WizardTemplate tpl, SkillSet skills);

    static void requireModelTemplate(ServiceModel m, WizardTemplate t);

private:
    friend std::unique_ptr<Service> serviceFromFields(const std::vector<std::string>& f);
    int id_ = 0;
    std::string name_;
    std::string shortDescription_;
    std::string fullDescription_;
    std::string imageKey_;
    bool active_ = false;
    int sortOrder_ = 0;
    WizardTemplate template_;
    SkillSet requiredSkills_;
    std::vector<Tariff> tariffs_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Service& s) { return s.writeTo(os); }
};

std::unique_ptr<Service> serviceFromFields(const std::vector<std::string>& f);

// Цена часа берётся у зала (запись или аренда). Тарифов нет.
class HourlyService : public Service {
public:
    HourlyService(ServicePosition position, std::string name, std::string shortDescription, std::string fullDescription, std::string imageKey, HourlyMode mode, SkillSet skills);
    HourlyMode mode() const { return mode_; }
    ServiceModel model() const override { return ServiceModel::HOURLY; }
    bool usesTariffs() const override { return false; }
    void validateParams(const ServiceParams& p) const override;
    // (цена часа зала + продюсер) * часы, продюсер только у записи
    double price(const ServiceParams& p, const PricingContext& ctx) const override;
    std::optional<SessionType> slotType(const ServiceParams& p) const override;
    double slotHours(const ServiceParams& p) const override;
    std::string extraField() const override { return toString(mode_); }
private:
    HourlyMode mode_;
};

// Цена тарифа за один трек. Офлайн-вариант занимает слот 2 часа на трек (не более 6 треков).
class PerTrackService : public Service {
public:
    static constexpr int kMaxTracks = MixingSession::kMaxTracks;
    static constexpr double kSlotHoursPerTrack = 2.0;
    PerTrackService(int id, std::string name, std::string shortDescription, std::string fullDescription,
                    std::string imageKey, SkillSet skills, int sortOrder);
    ServiceModel model() const override { return ServiceModel::PER_TRACK; }
    bool usesTariffs() const override { return true; }
    void validateParams(const ServiceParams& p) const override;
    double price(const ServiceParams& p, const PricingContext& ctx) const override;
    std::optional<SessionType> slotType(const ServiceParams& p) const override;
    double slotHours(const ServiceParams& p) const override;
};

// Цена тарифа целиком. Тариф может включать слот записи (например, «Песня в подарок»).
class FixedTariffService : public Service {
public:
    FixedTariffService(ServicePosition position, std::string name, std::string shortDescription, std::string fullDescription, std::string imageKey, WizardTemplate tpl, SkillSet skills);
    ServiceModel model() const override { return ServiceModel::FIXED; }
    bool usesTariffs() const override { return true; }
    void validateParams(const ServiceParams& p) const override;
    double price(const ServiceParams& p, const PricingContext& ctx) const override;
    std::optional<SessionType> slotType(const ServiceParams& p) const override;
    double slotHours(const ServiceParams& p) const override;
};
