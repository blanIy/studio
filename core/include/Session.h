#pragma once
#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <utility>

#include "DateTime.h"
#include "Skills.h"

enum class SessionType { RECORDING, MIXING, MASTERING, REHEARSAL, RENTAL };
enum class SessionStatus { PLANNED, CONFIRMED, CANCELLED };
// Последнее вмешательство администратора (клиент видит его и причину в «Моих записях»).
enum class AdminAction { NONE, RESCHEDULED, REASSIGNED, CANCELLED, ROOM_CHANGED };

std::string toString(SessionType t);
std::string typeLabel(SessionType t);
SessionType sessionTypeFromString(const std::string& s);
bool requiresProject(SessionType t);  // запись, сведение и мастеринг привязаны к проекту
std::optional<Skill> requiredSkill(SessionType t);  // умение исполнителя; у аренды нет
std::string toString(SessionStatus s);
std::string statusLabel(SessionStatus s);
SessionStatus sessionStatusFromString(const std::string& s);
std::string toString(AdminAction a);
std::string adminActionLabel(AdminAction a);  // «перенесена администратором» и т. п.
AdminAction adminActionFromString(const std::string& s);

// Данные для расчёта стоимости собирает Studio, а сам расчёт — полиморфный.
struct CostContext {
    double roomRecordingRate = 0.0;  // цена часа записи в зале (со звукорежиссёром)
    double roomRentalRate = 0.0;     // цена часа аренды зала (без работника)
    double producerRate = 0.0;       // доплата за час при участии продюсера
    double trackPrice = 0.0;         // цена одного трека (сведение, мастеринг)
    double discountPercent = 0.0;    // скидка клиента
    double rentalSum = 0.0;          // аренда оборудования
};

struct SessionData {
    int id = 0;
    int clientId = 0;
    int engineerId = 0;
    int roomId = 0;
    int projectId = 0;
    int producerId = 0;
    DateTime start;
    double durationHours = 1.0;
    std::vector<int> rentedEquipmentIds;
    SessionStatus status = SessionStatus::PLANNED;
    AdminAction adminAction = AdminAction::NONE;
    std::string adminNote;  // причина вмешательства администратора
};

// Доступ к данным сессии без операций расписания и расчёта стоимости.
class SessionState {
public:
    int getId() const { return d_.id; }
    int clientId() const { return d_.clientId; }
    int engineerId() const { return d_.engineerId; }
    int roomId() const { return d_.roomId; }
    int projectId() const { return d_.projectId; }
    int producerId() const { return d_.producerId; }
    const DateTime& start() const { return d_.start; }
    double durationHours() const { return d_.durationHours; }
    const std::vector<int>& rentedEquipmentIds() const { return d_.rentedEquipmentIds; }
    SessionStatus status() const { return d_.status; }
    AdminAction adminAction() const { return d_.adminAction; }
    const std::string& adminNote() const { return d_.adminNote; }
protected:
    explicit SessionState(SessionData&& data) : d_(std::move(data)) {}
    ~SessionState() = default;

private:
    friend class Session;
    SessionData d_;
};

// Абстрактная сессия (лаб. 3, 4). Наследники: Recording, Mixing, Mastering, Rehearsal, Rental.
class Session : public SessionState {
public:
    static constexpr double kMinHours = 0.5;
    static constexpr double kMaxHours = 12.0;
    static constexpr std::size_t kMaxAdminNoteLength = 300;

    virtual ~Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    DateTime end() const;

    void setId(int id) { d_.id = id; }
    void confirm();
    void cancel();
    // Правки расписания (проверки конфликтов выполняет Studio).
    void setStart(const DateTime& start) { d_.start = start; }
    void setRoomId(int roomId);
    void setEngineerId(int engineerId);  // 0 допустим только у аренды
    void markAdminAction(AdminAction action, std::string note);
    void replaceRentedEquipment(int oldId, int newId);  // замена арендованной позиции (запасной из склада)
    void removeRentedEquipment(int id);
    void setRentedEquipment(std::vector<int> ids) { d_.rentedEquipmentIds = std::move(ids); }
    bool overlaps(const Session& other) const;

    // Полиморфный интерфейс
    virtual SessionType type() const = 0;                  // чисто виртуальный
    virtual std::string typeName() const = 0;              // чисто виртуальный
    virtual int param() const = 0;                         // специфический параметр типа
    virtual std::string paramLabel() const = 0;
    virtual double calculateCost(const CostContext& ctx) const = 0;  // чисто виртуальный
    virtual void printInfo(std::ostream& os) const;

    std::string toRecord() const;

    auto operator<=>(const Session& o) const { return d_.start <=> o.d_.start; }

protected:
    // engineerRequired = false только у аренды без работника (engineerId = 0 допустим)
    Session(SessionData data, bool engineerRequired);
    // Скидка клиента применяется к итогу позиции, округление до 0.01.
    static double applyDiscount(double sum, double discountPercent);

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Session& s) { return s.writeTo(os); }
};


class RecordingSession : public Session {
public:
    RecordingSession(SessionData d, int tracksCount);
    SessionType type() const override { return SessionType::RECORDING; }
    std::string typeName() const override { return "Запись"; }
    int param() const override { return tracks_; }
    std::string paramLabel() const override { return "треков"; }
    // (цена часа записи + продюсер) * часы + аренда оборудования
    double calculateCost(const CostContext& ctx) const override;
private:
    int tracks_;
};

class MixingSession : public Session {
public:
    static constexpr int kMaxTracks = 6;
    MixingSession(SessionData d, int tracksCount);
    SessionType type() const override { return SessionType::MIXING; }
    std::string typeName() const override { return "Сведение"; }
    int param() const override { return tracks_; }
    std::string paramLabel() const override { return "треков"; }
    // цена трека * число треков
    double calculateCost(const CostContext& ctx) const override;
private:
    int tracks_;
};

class MasteringSession : public Session {
public:
    MasteringSession(SessionData d, int tracksCount);
    SessionType type() const override { return SessionType::MASTERING; }
    std::string typeName() const override { return "Мастеринг"; }
    int param() const override { return tracks_; }
    std::string paramLabel() const override { return "треков"; }
    // цена трека * число треков
    double calculateCost(const CostContext& ctx) const override;
private:
    int tracks_;
};

class RehearsalSession : public Session {
public:
    RehearsalSession(SessionData d, int musiciansCount);
    SessionType type() const override { return SessionType::REHEARSAL; }
    std::string typeName() const override { return "Репетиция"; }
    int param() const override { return musicians_; }
    std::string paramLabel() const override { return "музыкантов"; }
    // как запись: (цена часа записи + продюсер) * часы + аренда оборудования
    double calculateCost(const CostContext& ctx) const override;
private:
    int musicians_;
};

// Аренда зала без работника: звукорежиссёр не обязателен (engineerId = 0).
class RentalSession : public Session {
public:
    RentalSession(SessionData d, int guestsCount);
    SessionType type() const override { return SessionType::RENTAL; }
    std::string typeName() const override { return "Аренда"; }
    int param() const override { return guests_; }
    std::string paramLabel() const override { return "гостей"; }
    // цена часа аренды * часы + аренда оборудования
    double calculateCost(const CostContext& ctx) const override;
private:
    int guests_;
};

std::unique_ptr<Session> makeSession(SessionType type, SessionData data, int param);
std::unique_ptr<Session> sessionFromFields(const std::vector<std::string>& f);
