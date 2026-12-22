#pragma once
#include <string_view>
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

class Studio {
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
    void removeRoom(int id);  // нет сессий, тарифов и установленного оборудования
    void removeEquipment(int id);
    void removeProject(int id);
    void removeTrack(int id);

    // Каталог услуг
    int addService(std::unique_ptr<Service> s);
    void removeService(int id);
    bool serviceNameTaken(const std::string& name, int exceptId = 0) const;
    void checkTariffRooms(const Service& s) const;  // залы, указанные в тарифах, существуют
    void checkTariffRoom(const Tariff& t) const;
    PricingContext pricingContext(int clientId, int roomId, int producerId) const;
    PricingContext pricingContext(int clientId, const ServiceParams& params) const;  // с арендой оборудования
    void validateCatalog() const;  // после загрузки: активные услуги готовы к продаже

    // Заказы и позиции («Мои покупки»). Бизнес-логику оформления ведёт CheckoutService.
    int addOrder(Order o);
    void removeOrder(int id);
    int addOrderItem(OrderItem item);
    void removeOrderItem(int id);
    OrderItem& orderItemMutable(int id);
    int openOrderIdOf(int clientId) const;                       // 0, если открытого заказа нет
    std::vector<const OrderItem*> itemsOfOrder(int orderId) const;
    std::vector<const OrderItem*> itemsOfClient(int clientId) const;  // новые первыми
    bool serviceHasOrders(int serviceId) const;
    bool tariffInUse(int serviceId, int tariffId) const;
    bool slotIsFree(int roomId, int clientId, const DateTime& start, double hours) const;  // зал и клиент свободны
    bool roomIsUsable(int roomId) const;  // нет неисправного критичного оборудования
    void validateSlotInterval(const DateTime& start, double hours) const { checkWorkingInterval(start, hours); }
    // Откат оформления заказа: убирает заявку и созданную по ней сессию (если счёта по сессии нет).
    void discardRequest(int requestId);
    const OrderItem* orderItemOfSession(int sessionId) const;
    int roomOfEquipment(int equipmentId) const;  // 0, если оборудование на складе

    // Время и автор действий для журнала. Без часов берётся последнее известное время (из входа и операций с «now»).
    void setClock(std::function<DateTime()> clock) { activityContext_.clock_ = std::move(clock); }
    DateTime currentTime() const { return activityContext_.clock_ ? activityContext_.clock_() : activityContext_.lastNow_; }
    void noteTime(const DateTime& t) { if (activityContext_.lastNow_ < t) activityContext_.lastNow_ = t; }
    void setActor(std::string actor) { activityContext_.actor_ = std::move(actor); }
    const std::string& actor() const { return activityContext_.actor_; }
    void audit(AuditCategory category, const std::string& text);
    const Repository<AuditEntry>& auditLog() const { return audit_; }

    // Уведомления создаёт ядро. Возвращают id созданных записей (дубликат по ключу не создаётся).
    const Repository<Notification>& notifications() const { return notifications_; }
    Notification& notificationMutable(int id) { return notifications_.get(id); }
    std::vector<int> notifyClient(int clientId, NotificationType type, std::string_view title, std::string_view text,
                                  NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyEngineer(int engineerId, NotificationType type, std::string_view title, std::string_view text,
                                    NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyAdmins(NotificationType type, std::string_view title, std::string_view text,
                                  NotificationLinks links = {}, std::string_view key = "");
    std::vector<int> notifyUser(int userId, NotificationData data);
    void removeNotification(int id);

    // Предложения переноса при поломке
    const Repository<RescheduleOffer>& offers() const { return offers_; }
    RescheduleOffer& offerMutable(int id) { return offers_.get(id); }
    int addOffer(RescheduleOffer offer);
    void removeOffer(int id);
    std::string describeSession(const Session& s) const;
    void notifySessionChange(const Session& s, NotificationType type, const std::string& title, const std::string& text,
                             const DateTime& now);
    void installEquipment(int roomId, int equipmentId);
    void uninstallEquipment(int roomId, int equipmentId);
    void reportBroken(int equipmentId);
    void repairEquipment(int equipmentId);
    void advanceProject(int projectId, ProjectStatus next);

    int planSession(SessionType type, SessionData data, int param);
    void confirmSession(int sessionId);
    void cancelSession(int sessionId);
    void removePlannedSession(int sessionId);
    double calculateSessionCost(int sessionId) const;
    double estimateCost(SessionType type, int typeParam, double hours, CostParticipants participants, const std::vector<int>& rentedEquipmentIds = {}, double trackPrice = 0.0) const;
    int issueInvoice(int sessionId);
    void payInvoice(int invoiceId, const DateTime& when);
    std::optional<DateTime> findFreeSlot(int roomId, int engineerId, const DateTime& day, double hours) const;

    // Свободные начала (шаг 30 мин, 08:00–24:00) для зала и конкретного инженера (0 = без инженера).
    // Учитывает занятость зала, клиента и жёсткие ограничения инженера (canTakeSession).
    std::vector<DateTime> freeSlots(int roomId, int engineerId, const DateTime& day, double hours,
                                    const SlotOptions& opt = {}) const;
    // То же для режима «любой инженер»: слот свободен, если подходит хотя бы один звукорежиссёр.
    std::vector<DateTime> freeSlotsAnyEngineer(int roomId, const DateTime& day, double hours,
                                               const SlotOptions& opt = {}) const;

    EngineerBlock engineerBlock(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                                int ignoreSessionId = 0) const;
    bool canTakeSession(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                        int ignoreSessionId = 0) const {
        return engineerBlock(engineerId, skill, start, hours, ignoreSessionId) == EngineerBlock::NONE;
    }
    EngineerDayLoad engineerDayLoad(int engineerId, const DateTime& day, int ignoreSessionId = 0) const;
    // Умный подбор: среди подходящих (canTakeSession) меньше прирост присутствия в студии в этот день
    // (инженер без сеансов в этот день — максимальный штраф), затем меньше загрузка за день, затем меньше id.
    std::optional<int> pickEngineer(Skill skill, const DateTime& start, double hours, int ignoreSessionId = 0) const;

    // Правка сессий администратором (причина обязательна, видна клиенту).
    // Клиент и звукорежиссёр получают уведомление; при отмене оплаченная позиция возвращается полностью.
    void rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason, const DateTime& now);
    void reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now);
    void cancelSessionByAdmin(int sessionId, const std::string& reason, const DateTime& now);
    // Перенос сессии в другой зал и/или время с теми же проверками. Арендованное оборудование, которого нет
    // в новом зале, снимается; возвращает id снятых позиций. При ошибке сессия не меняется.
    std::vector<int> moveSession(int sessionId, int roomId, const DateTime& start, AdminAction action, const std::string& note);
    Session& sessionMutable(int id) { return *sessions_.get(id); }
    // Изменяемый доступ для сервиса администратора (AdminService проверяет права и пишет журнал)
    Client& clientMutable(int id) { return clients_.get(id); }
    SoundEngineer& engineerMutable(int id) { return engineers_.get(id); }
    Producer& producerMutable(int id) { return producers_.get(id); }
    StudioRoom& roomMutable(int id) { return rooms_.get(id); }

    int submitRequest(RequestData data, const DateTime& now);
    int approveRequest(int requestId, const ApprovalData& a, const DateTime& now);
    void rejectRequest(int requestId, const std::string& reason, const DateTime& now);
    void cancelRequest(int requestId, const DateTime& now);

    const Repository<Client>& clients() const { return clients_; }
    const Repository<SoundEngineer>& engineers() const { return engineers_; }
    const Repository<Producer>& producers() const { return producers_; }
    const Repository<Equipment>& equipment() const { return equipment_; }
    const Repository<StudioRoom>& rooms() const { return rooms_; }
    const Repository<Project>& projects() const { return projects_; }
    const Repository<std::unique_ptr<Session>>& sessions() const { return sessions_; }
    const Repository<Invoice>& invoices() const { return invoices_; }
    const Repository<User>& users() const { return users_; }
    Repository<User>& usersMutable() { return users_; }
    const Repository<Track>& tracks() const { return tracks_; }
    Repository<Track>& tracksMutable() { return tracks_; }
    const Repository<BookingRequest>& requests() const { return requests_; }
    const Repository<std::unique_ptr<Service>>& services() const { return services_; }
    Repository<std::unique_ptr<Service>>& servicesMutable() { return services_; }
    const Repository<Order>& orders() const { return orders_; }
    const Repository<OrderItem>& orderItems() const { return orderItems_; }

    std::vector<const Person*> allPeople() const;
    std::vector<const Client*> findClients(const std::string& nameSubstr, double minDiscount, double maxDiscount) const;
    std::vector<const Session*> sessionsSortedByStart() const;
    std::vector<const Session*> sessionsBetween(const DateTime& from, const DateTime& to) const;
    std::vector<const Project*> projectsOfClient(int clientId) const;
    std::vector<const Project*> projectsOfEngineer(int engineerId) const;
    std::vector<const Session*> upcomingSessionsOfClient(int clientId, const DateTime& now, std::size_t limit = 0) const;
    std::vector<const Session*> upcomingSessionsOfEngineer(int engineerId, const DateTime& now, std::size_t limit = 0) const;
    std::vector<const Track*> tracksOfProject(int projectId) const;
    std::vector<const BookingRequest*> requestsOfClient(int clientId) const;
    std::vector<const BookingRequest*> pendingRequests() const;
    std::vector<Assignment> availableAssignments(int requestId) const;
    std::vector<const Equipment*> brokenEquipment() const;
    std::map<EquipmentType, std::vector<const Equipment*>> equipmentByType() const;
    std::map<std::string, int, std::less<>> sessionCountByType() const;
    std::map<int, double> engineerHours() const;
    std::unordered_map<int, double> revenueByClient() const;
    std::set<std::string, std::less<>> projectGenres() const;
    const Client* topClient() const;
    StudioStats statistics() const;
    const std::deque<std::string>& recentActivity() const { return activity_; }

    void setLogger(std::function<void(const std::string&)> logger) { logger_ = std::move(logger); }
    const std::function<void(const std::string&)>& logger() const { return logger_; }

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
    std::deque<std::string> activity_;
    std::function<void(const std::string&)> logger_;
    struct ActivityContext {
        std::function<DateTime()> clock_;
        DateTime lastNow_{2000, 1, 1, 0, 0};
        std::string actor_ = "система";
    };
    ActivityContext activityContext_;

};