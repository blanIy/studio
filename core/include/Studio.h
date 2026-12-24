#pragma once
#include <string_view>
#include <utility>
#include <cstddef>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "BookingRequest.h"
#include "Equipment.h"
#include "Invoice.h"
#include "Person.h"
#include "Project.h"
#include "Repository.h"
#include "Session.h"
#include "StudioRoom.h"
#include "Audit.h"
#include "Notification.h"
#include "Order.h"
#include "RescheduleOffer.h"
#include "Pricing.h"
#include "Service.h"
#include "Track.h"
#include "User.h"

struct StudioStats {
    std::size_t clients = 0;
    std::size_t engineers = 0;
    std::size_t rooms = 0;
    std::size_t equipment = 0;
    std::size_t projects = 0;
    std::size_t sessionsTotal = 0;
    std::size_t sessionsConfirmed = 0;
    std::size_t sessionsCancelled = 0;
    std::size_t requestsTotal = 0;
    std::size_t requestsPending = 0;
    std::size_t invoicesUnpaid = 0;
    double revenuePaid = 0.0;
    double revenueUnpaid = 0.0;
    double averageInvoice = 0.0;
    const Invoice* maxInvoice = nullptr;
    const Invoice* minInvoice = nullptr;
};

struct ApprovalData {
    int roomId = 0;
    int engineerId = 0;
    int producerId = 0;
    std::vector<int> rentedEquipmentIds;
    std::optional<DateTime> start;
    std::optional<double> hours;
};

// Почему звукорежиссёр не может взять сессию (проверки идут в этом порядке).
enum class EngineerBlock { NONE, NO_SKILL, BUSY, BREAK_TOO_SHORT, DAY_HOURS_LIMIT, DAY_SESSIONS_LIMIT };
std::string engineerBlockLabel(EngineerBlock b);

// Интервал занятости в минутах от эпохи DateTime.
struct TimeSpan {
    long long start = 0;
    long long end = 0;
};

// Загрузка звукорежиссёра за один день (по подтверждённым сессиям).
struct EngineerDayLoad {
    int sessions = 0;
    long long minutes = 0;          // суммарная длительность сессий
    long long firstStartMin = 0;    // начало первой сессии (минуты от эпохи DateTime)
    long long lastEndMin = 0;       // конец последней сессии
    long long presenceMinutes() const { return sessions == 0 ? 0 : lastEndMin - firstStartMin; }
};

// Дополнительные условия поиска свободного времени.
struct SlotOptions {
    std::optional<Skill> skill;  // нужное умение инженера
    int clientId = 0;            // клиент не может быть в двух сессиях сразу
    int ignoreSessionId = 0;     // правка существующей сессии: её саму не считаем помехой
};

struct Assignment {
    int roomId = 0;
    int engineerId = 0;
};

struct NotificationLinks {
    int orderId = 0;
    int sessionId = 0;
    int offerId = 0;
};

struct CostParticipants { int roomId; int engineerId; int clientId = 0; int producerId = 0; };

class Studio;

// Non-owning views propagate constness to their shared model and cannot escape by value.
template <typename Component>
class StudioViewOwner {
    friend Component;
public:
    StudioViewOwner(const StudioViewOwner&) = delete;
    StudioViewOwner& operator=(const StudioViewOwner&) = delete;
protected:
    Studio& owner() noexcept;
    const Studio& owner() const noexcept;
private:
    StudioViewOwner(StudioViewOwner&&) noexcept = default;
    StudioViewOwner& operator=(StudioViewOwner&&) noexcept = default;
    StudioViewOwner() noexcept = default;
    ~StudioViewOwner() = default;
};

class StudioActivity : private StudioViewOwner<StudioActivity> {
public:
    void setClock(std::function<DateTime()> clock);
    DateTime currentTime() const;
    void noteTime(const DateTime& t);
    void setActor(std::string actor);
    const std::string& actor() const;
    void audit(AuditCategory category, const std::string& text);
    const Repository<AuditEntry>& auditLog() const;
    const Repository<Notification>& notifications() const;
    Notification& notificationMutable(int id);
    std::vector<int> notifyClient(int clientId, NotificationType type, std::string_view title, std::string_view text,
                                  NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyEngineer(int engineerId, NotificationType type, std::string_view title, std::string_view text,
                                    NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyAdmins(NotificationType type, std::string_view title, std::string_view text,
                                  NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyUser(int userId, NotificationData data);
    void removeNotification(int id);
    const Repository<RescheduleOffer>& offers() const;
    RescheduleOffer& offerMutable(int id);
    int addOffer(RescheduleOffer offer);
    void removeOffer(int id);
    std::string describeSession(const Session& s) const;
    void notifySessionChange(const Session& s, NotificationType type, const std::string& title, const std::string& text,
                             const DateTime& now);
    const std::deque<std::string>& recentActivity() const;
    void setLogger(std::function<void(const std::string&)> logger);
    const std::function<void(const std::string&)>& logger() const;
private:
    friend class Studio;
    friend class StudioViewOwner<StudioActivity>;
    StudioActivity() noexcept = default;
    ~StudioActivity() = default;
    StudioActivity(const StudioActivity&) = delete;
    StudioActivity& operator=(const StudioActivity&) = delete;
    StudioActivity(StudioActivity&&) noexcept = default;
    StudioActivity& operator=(StudioActivity&&) noexcept = default;
};

class StudioCatalog : private StudioViewOwner<StudioCatalog> {
public:
    int addService(std::unique_ptr<Service> s);
    void removeService(int id);
    bool serviceNameTaken(const std::string& name, int exceptId = 0) const;
    void checkTariffRooms(const Service& s) const;
    void checkTariffRoom(const Tariff& t) const;
    PricingContext pricingContext(int clientId, int roomId, int producerId) const;
    PricingContext pricingContext(int clientId, const ServiceParams& params) const;
    void validateCatalog() const;
    const Repository<std::unique_ptr<Service>>& services() const;
    Repository<std::unique_ptr<Service>>& servicesMutable();
private:
    friend class Studio;
    friend class StudioViewOwner<StudioCatalog>;
    StudioCatalog() noexcept = default;
    ~StudioCatalog() = default;
    StudioCatalog(const StudioCatalog&) = delete;
    StudioCatalog& operator=(const StudioCatalog&) = delete;
    StudioCatalog(StudioCatalog&&) noexcept = default;
    StudioCatalog& operator=(StudioCatalog&&) noexcept = default;
};

class StudioOrders : private StudioViewOwner<StudioOrders> {
public:
    int addOrder(Order o);
    void removeOrder(int id);
    int addOrderItem(OrderItem item);
    void removeOrderItem(int id);
    OrderItem& orderItemMutable(int id);
    int openOrderIdOf(int clientId) const;
    std::vector<const OrderItem*> itemsOfOrder(int orderId) const;
    std::vector<const OrderItem*> itemsOfClient(int clientId) const;
    bool serviceHasOrders(int serviceId) const;
    bool tariffInUse(int serviceId, int tariffId) const;
    void discardRequest(int requestId);
    const OrderItem* orderItemOfSession(int sessionId) const;
    int submitRequest(RequestData data, const DateTime& now);
    int approveRequest(int requestId, const ApprovalData& a, const DateTime& now);
    void rejectRequest(int requestId, const std::string& reason, const DateTime& now);
    void cancelRequest(int requestId, const DateTime& now);
    std::vector<const BookingRequest*> requestsOfClient(int clientId) const;
    std::vector<const BookingRequest*> pendingRequests() const;
    std::vector<Assignment> availableAssignments(int requestId) const;
private:
    friend class Studio;
    friend class StudioViewOwner<StudioOrders>;
    StudioOrders() noexcept = default;
    ~StudioOrders() = default;
    StudioOrders(const StudioOrders&) = delete;
    StudioOrders& operator=(const StudioOrders&) = delete;
    StudioOrders(StudioOrders&&) noexcept = default;
    StudioOrders& operator=(StudioOrders&&) noexcept = default;
};

class StudioPeople : private StudioViewOwner<StudioPeople> {
public:
    int registerClient(Client c);
    int registerEngineer(SoundEngineer e);
    int registerProducer(Producer p);
    int registerEquipment(Equipment e);
    int registerRoom(StudioRoom r);
    int createProject(Project p);
    int registerUser(User u);
    int addTrack(Track t);
    void setClientDiscount(int clientId, double percent);
    void removeClient(int id);
    void removeEngineer(int id);
    void removeProducer(int id);
    void removeRoom(int id);
    void removeEquipment(int id);
    void removeProject(int id);
    void removeTrack(int id);
    void installEquipment(int roomId, int equipmentId);
    void uninstallEquipment(int roomId, int equipmentId);
    void reportBroken(int equipmentId);
    void repairEquipment(int equipmentId);
    void advanceProject(int projectId, ProjectStatus next);
    Client& clientMutable(int id);
    SoundEngineer& engineerMutable(int id);
    Producer& producerMutable(int id);
    StudioRoom& roomMutable(int id);
    std::vector<const Person*> allPeople() const;
    std::vector<const Client*> findClients(const std::string& nameSubstr, double minDiscount, double maxDiscount) const;
    const Client* topClient() const;
private:
    friend class Studio;
    friend class StudioViewOwner<StudioPeople>;
    StudioPeople() noexcept = default;
    ~StudioPeople() = default;
    StudioPeople(const StudioPeople&) = delete;
    StudioPeople& operator=(const StudioPeople&) = delete;
    StudioPeople(StudioPeople&&) noexcept = default;
    StudioPeople& operator=(StudioPeople&&) noexcept = default;
};

class StudioQueries : private StudioViewOwner<StudioQueries> {
public:
    const Repository<Client>& clients() const;
    const Repository<SoundEngineer>& engineers() const;
    const Repository<Producer>& producers() const;
    const Repository<Equipment>& equipment() const;
    const Repository<StudioRoom>& rooms() const;
    const Repository<Project>& projects() const;
    const Repository<std::unique_ptr<Session>>& sessions() const;
    const Repository<Invoice>& invoices() const;
    const Repository<User>& users() const;
    Repository<User>& usersMutable();
    const Repository<Track>& tracks() const;
    Repository<Track>& tracksMutable();
    const Repository<BookingRequest>& requests() const;
    const Repository<Order>& orders() const;
    const Repository<OrderItem>& orderItems() const;
    std::vector<const Session*> sessionsSortedByStart() const;
    std::vector<const Session*> sessionsBetween(const DateTime& from, const DateTime& to) const;
    std::vector<const Project*> projectsOfClient(int clientId) const;
    std::vector<const Project*> projectsOfEngineer(int engineerId) const;
    std::vector<const Session*> upcomingSessionsOfClient(int clientId, const DateTime& now, std::size_t limit = 0) const;
    std::vector<const Session*> upcomingSessionsOfEngineer(int engineerId, const DateTime& now, std::size_t limit = 0) const;
    std::vector<const Track*> tracksOfProject(int projectId) const;
    std::vector<const Equipment*> brokenEquipment() const;
    std::map<EquipmentType, std::vector<const Equipment*>> equipmentByType() const;
    std::map<std::string, int, std::less<>> sessionCountByType() const;
    std::map<int, double> engineerHours() const;
    std::unordered_map<int, double> revenueByClient() const;
    std::set<std::string, std::less<>> projectGenres() const;
    StudioStats statistics() const;
private:
    friend class Studio;
    friend class StudioViewOwner<StudioQueries>;
    StudioQueries() noexcept = default;
    ~StudioQueries() = default;
    StudioQueries(const StudioQueries&) = delete;
    StudioQueries& operator=(const StudioQueries&) = delete;
    StudioQueries(StudioQueries&&) noexcept = default;
    StudioQueries& operator=(StudioQueries&&) noexcept = default;
};

class StudioSchedule : private StudioViewOwner<StudioSchedule> {
public:
    bool slotIsFree(int roomId, int clientId, const DateTime& start, double hours) const;
    bool roomIsUsable(int roomId) const;
    void validateSlotInterval(const DateTime& start, double hours) const;
    int roomOfEquipment(int equipmentId) const;
    int planSession(SessionType type, SessionData data, int param);
    void confirmSession(int sessionId);
    void cancelSession(int sessionId);
    void removePlannedSession(int sessionId);
    double calculateSessionCost(int sessionId) const;
    double estimateCost(SessionType type, int typeParam, double hours, CostParticipants participants, const std::vector<int>& rentedEquipmentIds = {}, double trackPrice = 0.0) const;
    int issueInvoice(int sessionId);
    void payInvoice(int invoiceId, const DateTime& when);
    std::optional<DateTime> findFreeSlot(int roomId, int engineerId, const DateTime& day, double hours) const;
    std::vector<DateTime> freeSlots(int roomId, int engineerId, const DateTime& day, double hours,
                                    const SlotOptions& opt = {}) const;
    std::vector<DateTime> freeSlotsAnyEngineer(int roomId, const DateTime& day, double hours,
                                               const SlotOptions& opt = {}) const;
    EngineerBlock engineerBlock(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                                int ignoreSessionId = 0) const;
    bool canTakeSession(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                        int ignoreSessionId = 0) const;
    EngineerDayLoad engineerDayLoad(int engineerId, const DateTime& day, int ignoreSessionId = 0) const;
    std::optional<int> pickEngineer(Skill skill, const DateTime& start, double hours, int ignoreSessionId = 0) const;
    void rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason, const DateTime& now);
    void reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now);
    void cancelSessionByAdmin(int sessionId, const std::string& reason, const DateTime& now);
    std::vector<int> moveSession(int sessionId, int roomId, const DateTime& start, AdminAction action, const std::string& note);
    Session& sessionMutable(int id);
private:
    friend class Studio;
    friend class StudioViewOwner<StudioSchedule>;
    StudioSchedule() noexcept = default;
    ~StudioSchedule() = default;
    StudioSchedule(const StudioSchedule&) = delete;
    StudioSchedule& operator=(const StudioSchedule&) = delete;
    StudioSchedule(StudioSchedule&&) noexcept = default;
    StudioSchedule& operator=(StudioSchedule&&) noexcept = default;
};

class StudioStorage : private StudioViewOwner<StudioStorage> {
public:
    void restore(Client c);
    void restore(SoundEngineer e);
    void restore(Producer p);
    void restore(Equipment e);
    void restore(StudioRoom r);
    void restore(Project p);
    void restore(std::unique_ptr<Session> s);
    void restore(Invoice i);
    void restore(User u);
    void restore(Track t);
    void restore(BookingRequest r);
    void restore(std::unique_ptr<Service> s);
    void restoreTariff(int serviceId, Tariff t);
    void restore(Order o);
    void restore(AuditEntry e);
    void restore(Notification n);
    void restore(RescheduleOffer o);
    void restore(OrderItem item);
private:
    friend class Studio;
    friend class StudioViewOwner<StudioStorage>;
    StudioStorage() noexcept = default;
    ~StudioStorage() = default;
    StudioStorage(const StudioStorage&) = delete;
    StudioStorage& operator=(const StudioStorage&) = delete;
    StudioStorage(StudioStorage&&) noexcept = default;
    StudioStorage& operator=(StudioStorage&&) noexcept = default;
};


// MSVC needs this opt-in to lay out all empty operation bases without padding.
#if defined(_MSC_VER)
#define STUDIO_EMPTY_BASES __declspec(empty_bases)
#else
#define STUDIO_EMPTY_BASES
#endif
class STUDIO_EMPTY_BASES Studio : private StudioActivity, private StudioCatalog, private StudioOrders, private StudioPeople, private StudioQueries, private StudioSchedule, private StudioStorage {
public:
    static constexpr int kOpenHour = 8;
    static constexpr int kCloseHour = 24;
    static constexpr std::size_t kMaxPendingRequestsPerClient = 20;
    static constexpr std::size_t kMaxAuditEntries = 5000;
    static constexpr std::size_t kMaxNotifications = 5000;
    static constexpr double kMaxEngineerHoursPerDay = 8.0;
    static constexpr int kMinBreakMinutes = 30;
    static constexpr int kMaxEngineerSessionsPerDay = 5;
    static constexpr int kSlotStepMinutes = 30;
    static constexpr double kDefaultTrackPrice = 100.0;  // цена трека для сессий, созданных админом

    Studio();
    StudioActivity& activity() { return static_cast<StudioActivity&>(*this); }
    const StudioActivity& activity() const { return static_cast<const StudioActivity&>(*this); }
    StudioCatalog& catalog() { return static_cast<StudioCatalog&>(*this); }
    const StudioCatalog& catalog() const { return static_cast<const StudioCatalog&>(*this); }
    StudioOrders& orderOps() { return static_cast<StudioOrders&>(*this); }
    const StudioOrders& orderOps() const { return static_cast<const StudioOrders&>(*this); }
    StudioPeople& people() { return static_cast<StudioPeople&>(*this); }
    const StudioPeople& people() const { return static_cast<const StudioPeople&>(*this); }
    StudioQueries& queries() { return static_cast<StudioQueries&>(*this); }
    const StudioQueries& queries() const { return static_cast<const StudioQueries&>(*this); }
    StudioSchedule& schedule() { return static_cast<StudioSchedule&>(*this); }
    const StudioSchedule& schedule() const { return static_cast<const StudioSchedule&>(*this); }
    StudioStorage& persistence() { return static_cast<StudioStorage&>(*this); }
    const StudioStorage& persistence() const { return static_cast<const StudioStorage&>(*this); }

private:
    template <typename> friend class ::StudioViewOwner;
    friend class StudioActivity;
    friend class StudioCatalog;
    friend class StudioOrders;
    friend class StudioPeople;
    friend class StudioQueries;
    friend class StudioSchedule;
    friend class StudioStorage;
    void validateUserRefsAndLogin(const User& u) const;
    void validateTrackRules(const Track& t) const;
    void validateSessionRefs(const Session& s) const;
    void validateRequestRefs(const BookingRequest& r) const;
    void checkWorkingInterval(const DateTime& start, double durationHours) const;
    void checkWorkingHours(const Session& s) const;
    void checkAvailability(const Session& s) const;
    void checkEngineerRules(const Session& s) const;
    bool isSlotBusy(int roomId, int engineerId, int clientId, const DateTime& start, double hours) const;
    bool roomHasBrokenCriticalEquipment(int roomId) const;
    bool isRoomOrClientBusy(int roomId, int clientId, long long startMin, long long endMin, int ignoreSessionId) const;
    CostContext makeCostContext(int roomId, int clientId, int producerId, const std::vector<int>& rentedEquipmentIds,
                                double trackPrice) const;
    void logEvent(AuditCategory category, const std::string& msg);
    std::vector<TimeSpan> engineerDaySpans(int engineerId, const DateTime& day, int ignoreSessionId) const;
    double refundSessionItem(const Session& s, const DateTime& now);

    Repository<Client> clients_{"Клиент"};
    Repository<SoundEngineer> engineers_{"Звукорежиссёр"};
    Repository<Producer> producers_{"Продюсер"};
    Repository<Equipment> equipment_{"Оборудование"};
    Repository<StudioRoom> rooms_{"Зал"};
    Repository<Project> projects_{"Проект"};
    Repository<std::unique_ptr<Session>> sessions_{"Сессия"};
    Repository<Invoice> invoices_{"Счёт"};
    Repository<User> users_{"Пользователь"};
    Repository<Track> tracks_{"Трек"};
    Repository<BookingRequest> requests_{"Заявка"};
    Repository<std::unique_ptr<Service>> services_;
    Repository<Order> orders_;
    Repository<AuditEntry> audit_;
    Repository<Notification> notifications_;
    Repository<RescheduleOffer> offers_;

    Repository<OrderItem> orderItems_;
    // Keep the deque allocation out of Studio's move operations on MSVC.
    // The moved-from log remains readable and can lazily accept new entries.
    struct ActivityLog {
        std::unique_ptr<std::deque<std::string>> entries = std::make_unique<std::deque<std::string>>();
        std::deque<std::string>& values() {
            if (!entries) entries = std::make_unique<std::deque<std::string>>();
            return *entries;
        }
        const std::deque<std::string>& values() const {
            if (entries) return *entries;
            static const std::deque<std::string> empty;
            return empty;
        }
    };
    struct ActivityContext {
        ActivityLog activity_;
        std::function<void(const std::string&)> logger_;
        std::function<DateTime()> clock_;
        DateTime lastNow_{2000, 1, 1, 0, 0};
        std::string actor_ = "система";
    };
    ActivityContext activityContext_;

};
#undef STUDIO_EMPTY_BASES
// Only Studio can construct the component subobjects. These casts follow that fixed hierarchy.
template <typename Component>
inline Studio& StudioViewOwner<Component>::owner() noexcept {
    return static_cast<Studio&>(static_cast<Component&>(*this));
}

template <typename Component>
inline const Studio& StudioViewOwner<Component>::owner() const noexcept {
    return static_cast<const Studio&>(static_cast<const Component&>(*this));
}

// Inline views keep the original constant-time accessors available to the optimiser.
inline void StudioActivity::setClock(std::function<DateTime()> clock) { owner().activityContext_.clock_ = std::move(clock); }

inline DateTime StudioActivity::currentTime() const { return owner().activityContext_.clock_ ? owner().activityContext_.clock_() : owner().activityContext_.lastNow_; }

inline void StudioActivity::noteTime(const DateTime& t) { if (owner().activityContext_.lastNow_ < t) owner().activityContext_.lastNow_ = t; }

inline void StudioActivity::setActor(std::string actor) { owner().activityContext_.actor_ = std::move(actor); }

inline const std::string& StudioActivity::actor() const { return owner().activityContext_.actor_; }

inline const Repository<AuditEntry>& StudioActivity::auditLog() const { return owner().audit_; }

inline const Repository<Notification>& StudioActivity::notifications() const { return owner().notifications_; }

inline Notification& StudioActivity::notificationMutable(int id) { return owner().notifications_.get(id); }

inline const Repository<RescheduleOffer>& StudioActivity::offers() const { return owner().offers_; }

inline RescheduleOffer& StudioActivity::offerMutable(int id) { return owner().offers_.get(id); }

inline const std::deque<std::string>& StudioActivity::recentActivity() const { return owner().activityContext_.activity_.values(); }

inline void StudioActivity::setLogger(std::function<void(const std::string&)> logger) { owner().activityContext_.logger_ = std::move(logger); }

inline const std::function<void(const std::string&)>& StudioActivity::logger() const { return owner().activityContext_.logger_; }

inline const Repository<std::unique_ptr<Service>>& StudioCatalog::services() const { return owner().services_; }

inline Repository<std::unique_ptr<Service>>& StudioCatalog::servicesMutable() { return owner().services_; }

inline Client& StudioPeople::clientMutable(int id) { return owner().clients_.get(id); }

inline SoundEngineer& StudioPeople::engineerMutable(int id) { return owner().engineers_.get(id); }

inline Producer& StudioPeople::producerMutable(int id) { return owner().producers_.get(id); }

inline StudioRoom& StudioPeople::roomMutable(int id) { return owner().rooms_.get(id); }

inline const Repository<Client>& StudioQueries::clients() const { return owner().clients_; }

inline const Repository<SoundEngineer>& StudioQueries::engineers() const { return owner().engineers_; }

inline const Repository<Producer>& StudioQueries::producers() const { return owner().producers_; }

inline const Repository<Equipment>& StudioQueries::equipment() const { return owner().equipment_; }

inline const Repository<StudioRoom>& StudioQueries::rooms() const { return owner().rooms_; }

inline const Repository<Project>& StudioQueries::projects() const { return owner().projects_; }

inline const Repository<std::unique_ptr<Session>>& StudioQueries::sessions() const { return owner().sessions_; }

inline const Repository<Invoice>& StudioQueries::invoices() const { return owner().invoices_; }

inline const Repository<User>& StudioQueries::users() const { return owner().users_; }

inline Repository<User>& StudioQueries::usersMutable() { return owner().users_; }

inline const Repository<Track>& StudioQueries::tracks() const { return owner().tracks_; }

inline Repository<Track>& StudioQueries::tracksMutable() { return owner().tracks_; }

inline const Repository<BookingRequest>& StudioQueries::requests() const { return owner().requests_; }

inline const Repository<Order>& StudioQueries::orders() const { return owner().orders_; }

inline const Repository<OrderItem>& StudioQueries::orderItems() const { return owner().orderItems_; }

inline void StudioSchedule::validateSlotInterval(const DateTime& start, double hours) const { owner().checkWorkingInterval(start, hours); }

inline bool StudioSchedule::canTakeSession(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                        int ignoreSessionId) const {
        return owner().schedule().engineerBlock(engineerId, skill, start, hours, ignoreSessionId) == EngineerBlock::NONE;
    }

inline Session& StudioSchedule::sessionMutable(int id) { return *owner().sessions_.get(id); }
