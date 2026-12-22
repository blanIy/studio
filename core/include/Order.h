#pragma once
#include <functional>
#include <iosfwd>
#include <map>
#include <string>
#include <vector>

#include "DateTime.h"
#include "Pricing.h"

// Статусы позиции заказа. Слотовые позиции в интерфейсе показывают статус сессии (OrderService::statusText).
enum class OrderItemStatus { UNPAID, PAID, IN_PROGRESS, DONE, AWAITING_CLIENT, REFUNDED };
std::string toString(OrderItemStatus s);
std::string statusLabel(OrderItemStatus s);
OrderItemStatus orderItemStatusFromString(const std::string& s);

// OPEN: «Мои покупки» с неоплаченными позициями клиента (такой заказ у клиента один). PAID: оплаченный заказ.
enum class OrderStatus { OPEN, PAID };
std::string toString(OrderStatus s);
OrderStatus orderStatusFromString(const std::string& s);

namespace FileRole {
inline constexpr const char* kAudio = "audio";          // треки, минус, мультитрек
inline constexpr const char* kReference = "reference";  // референсы к брифу
inline constexpr const char* kCover = "cover";          // обложка релиза
}  // namespace FileRole

namespace DetailKey {
inline constexpr const char* kTrackTitle = "trackTitle";      // название трека (по нему создаётся проект)
inline constexpr const char* kGenre = "genre";
inline constexpr const char* kMood = "mood";
inline constexpr const char* kReferences = "references";
inline constexpr const char* kDeadline = "deadline";
inline constexpr const char* kComment = "comment";
inline constexpr const char* kReleaseTitle = "releaseTitle";
inline constexpr const char* kArtist = "artist";
inline constexpr const char* kPlatforms = "platforms";
inline constexpr const char* kReleaseDate = "releaseDate";
}  // namespace DetailKey

// Файл заказа. До оплаты path — файл на диске клиента, после оплаты — путь внутри каталога media.
struct OrderFile {
    static constexpr long long kMaxBytes = 200LL * 1024 * 1024;
    std::string role;
    std::string path;
    long long sizeBytes = 0;

    void validate() const;  // ValidationException: роль, расширение, размер
};

struct OrderItemData {
    int id = 0;
    int orderId = 0;
    int clientId = 0;
    int serviceId = 0;
    std::string serviceName;  // снимок названий на момент добавления
    std::string tariffName;
    ServiceParams params;
    double price = 0.0;       // со скидкой; после оплаты это цена на момент покупки
    double refundedAmount = 0.0;  // возвращено клиенту (частично или полностью)
    bool hasSlot = false;
    DateTime slotStart;
    int requestedEngineerId = 0;  // 0 = подобрать автоматически
    int engineerId = 0;           // исполнитель
    int sessionId = 0;            // созданная при оплате сессия
    int projectId = 0;
    std::map<std::string, std::string, std::less<>> details;
    std::vector<OrderFile> files;
    OrderItemStatus status = OrderItemStatus::UNPAID;
    DateTime createdAt;
    DateTime completedAt;  // имеет смысл только при DONE
};

class OrderItem {
public:
    static constexpr std::size_t kMaxFiles = 10;
    static constexpr std::size_t kMaxDetails = 16;
    static constexpr std::size_t kMaxDetailLength = 1000;

    OrderItem() = default;
    explicit OrderItem(OrderItemData data);

    int getId() const { return d_.id; }
    int getOrderId() const { return d_.orderId; }
    int getClientId() const { return d_.clientId; }
    const OrderItemData& data() const { return d_; }
    OrderItemStatus status() const { return d_.status; }
    bool isUnpaid() const { return d_.status == OrderItemStatus::UNPAID; }
    // Значение по ключу или пустая строка
    std::string detail(const std::string& key) const;

    void setId(int id);
    void setPrice(double price);  // только у неоплаченной позиции
    // UNPAID -> PAID: позиция переходит в оплаченный заказ, фиксируются цена, исполнитель, сессия, проект и файлы
    void applyPayment(int orderId, double price, int engineerId, int sessionId, int projectId,
                      std::vector<OrderFile> storedFiles);
    void assignExecutor(int engineerId);  // PAID или IN_PROGRESS, только позиция без слота
    void start();                         // PAID -> IN_PROGRESS (нужен исполнитель)
    void finish(const DateTime& at);      // PAID или IN_PROGRESS -> DONE
    void addRefund(double amount);        // условный возврат: сумма не больше остатка цены
    void markAwaitingClient();            // PAID -> AWAITING_CLIENT (предложение переноса при поломке)
    void resumeAfterOffer();              // AWAITING_CLIENT -> PAID
    void refundFully();                   // PAID или AWAITING_CLIENT -> REFUNDED, возвращается остаток цены
    double netPrice() const { return d_.price - d_.refundedAmount; }

    std::string toRecord() const;
    static OrderItem fromFields(const std::vector<std::string>& f);
    bool operator==(const OrderItem& o) const { return d_.id == o.d_.id; }

    static void validateDetails(const std::map<std::string, std::string, std::less<>>& details);
    static void validateFiles(const std::vector<OrderFile>& files);

private:
    void validate() const;
    OrderItemData d_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const OrderItem& item) { return item.writeTo(os); }
};

struct OrderData {
    int id = 0;
    int clientId = 0;
    DateTime createdAt;
    OrderStatus status = OrderStatus::OPEN;
    double discountPercent = 0.0;  // скидка клиента на момент оплаты
    double total = 0.0;            // сумма цен оплаченных позиций
};

class Order {
public:
    Order() = default;
    explicit Order(OrderData data);

    int getId() const { return d_.id; }
    int getClientId() const { return d_.clientId; }
    const DateTime& getCreatedAt() const { return d_.createdAt; }
    OrderStatus getStatus() const { return d_.status; }
    double getDiscountPercent() const { return d_.discountPercent; }
    double getTotal() const { return d_.total; }

    void setId(int id);

    std::string toRecord() const;
    static Order fromFields(const std::vector<std::string>& f);
    bool operator==(const Order& o) const { return d_.id == o.d_.id; }

private:
    OrderData d_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Order& order) { return order.writeTo(os); }
};

