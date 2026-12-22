#pragma once
#include <functional>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "AuthService.h"
#include "Order.h"
#include "PaymentGateway.h"
#include "Service.h"
#include "Studio.h"

// Что клиент выбрал в мастере заказа. Размеры файлов заполняет сервис.
struct NewOrderItem {
    int serviceId = 0;
    ServiceParams params;
    std::optional<DateTime> slotStart;  // обязательно для услуг со слотом
    int requestedEngineerId = 0;        // 0 = подобрать автоматически
    std::map<std::string, std::string, std::less<>> details;
    std::vector<OrderFile> files;       // роль и путь к файлу на диске клиента
};

struct CheckoutResult {
    int orderId = 0;
    double total = 0.0;
    std::string transactionId;
    std::vector<int> itemIds;
};

// «Мои покупки»: добавление позиций (статус «Не оплачено») и оплата.
// Неоплаченные позиции хранятся в открытом заказе клиента и не занимают слоты расписания:
// время бронируется только в момент оплаты, когда всё проверяется заново.
class CheckoutService {
public:
    static constexpr std::size_t kMaxUnpaidItems = 20;

    CheckoutService(Studio& studio, AuthService& auth, std::filesystem::path mediaDir);

    // Только клиент (Permission::PurchaseServices). Возвращает id позиции.
    int addItem(const NewOrderItem& item, const DateTime& now);
    void removeItem(int itemId);  // только своя неоплаченная позиция

    // Permission::ViewOwnOrders
    std::vector<const OrderItem*> myItems() const;      // все позиции клиента, новые первыми
    std::vector<const OrderItem*> unpaidItems() const;  // неоплаченные, по id
    // Актуальная цена неоплаченной позиции по текущим тарифам и скидке (может отличаться от цены при добавлении)
    double currentPrice(const OrderItem& item) const;
    double unpaidTotal(const std::vector<int>& itemIds = {}) const;

    // Оплата выбранных позиций (пустой список = все неоплаченные). Данные карты очищаются в любом исходе.
    // Фаза 1: проверка всего без изменений. Затем списание. Фаза 2: проекты, сессии, файлы, заказ;
    // при сбое всё откатывается, платёж возвращается.
    CheckoutResult checkout(const std::vector<int>& itemIds, IPaymentGateway& gateway, PaymentDetails& card,
                            const DateTime& now);

private:
    struct Plan {
        OrderItem* item = nullptr;
        const Service* service = nullptr;
        double price = 0.0;
        std::optional<SessionType> slotType;
        double slotHours = 0.0;
    };

    struct CommitContext {
        int clientId;
        const DateTime& now;
        int orderId;
        const std::filesystem::path& orderDir;
        std::vector<std::function<void()>>& undo;
        bool dirCreated = false;
    };
    static std::vector<OrderFile> storeFiles(const std::vector<OrderFile>& checkedFiles, int itemId, CommitContext& context);
    void applyPlan(Plan& plan, const std::vector<OrderFile>& checkedFiles, CommitContext& context);
    void sendCheckoutNotifications(int clientId, int orderId, double total, const std::vector<Plan>& plans,
                                   std::vector<int>& created, std::vector<std::function<void()>>& undo);

    int requireClient(Permission permission) const;
    Plan validate(const OrderItemData& data, int clientId, const DateTime& now, std::vector<OrderFile>* checkedFiles) const;
    void validateDetails(const OrderItemData& data, const Service& service, const Plan& plan, int clientId,
                         std::vector<OrderFile>* checkedFiles) const;
    void validateSlot(const OrderItemData& data, int clientId, const DateTime& now, const Plan& plan) const;
    void checkNoOverlap(const OrderItemData& data, double hours, int clientId, const Plan* other, int exceptItemId) const;
    OrderFile checkFile(const OrderFile& f) const;
    std::vector<int> selectItems(const std::vector<int>& itemIds, int clientId) const;

    Studio& studio_;
    AuthService& auth_;
    std::filesystem::path mediaDir_;
};
