#pragma once
#include <string>
#include <vector>

#include "AuthService.h"
#include "RescheduleOffer.h"
#include "Studio.h"

// Что сделано для будущей сессии при поломке оборудования.
struct FailureAction {
    enum class Kind { EQUIPMENT_REPLACED, RENTAL_REMOVED, ROOM_CHANGED, OFFER_CREATED, NO_IMPACT };
    Kind kind = Kind::NO_IMPACT;
    int sessionId = 0;
    int offerId = 0;
    int spareId = 0;      // запасное оборудование (для EQUIPMENT_REPLACED)
    int roomId = 0;       // новый зал (для ROOM_CHANGED)
    double refund = 0.0;  // условный возврат клиенту
    std::string text;
};

struct FailureReport {
    int equipmentId = 0;
    int sessionsAffected = 0;
    std::vector<FailureAction> actions;
};

// Поломка оборудования. Три уровня, сверху вниз:
// 1) замена запасным из склада (клиенты ничего не замечают);
// 2) арендованная позиция без замены снимается с условным возвратом; сессия в зале с неисправным критичным
//    оборудованием переносится в свободный зал на то же время (разница в цене возвращается);
// 3) иначе клиенту предлагаются до трёх ближайших свободных окон (сегодня и 7 дней вперёд) либо возврат денег.
class EquipmentFailureService {
public:
    static constexpr int kOfferWindowDays = 7;

    EquipmentFailureService(Studio& studio, AuthService& auth);

    // Сообщение о поломке: Permission::ReportEquipmentState. Помечает оборудование неисправным и обрабатывает последствия.
    FailureReport reportBroken(int equipmentId, const DateTime& now);
    // Обработка уже неисправного оборудования (вызывается ядром; права не проверяются)
    FailureReport handle(int equipmentId, const DateTime& now);

    // Клиент (Permission::ViewOwnOrders)
    std::vector<const RescheduleOffer*> myOffers() const;
    void acceptOffer(int offerId, int optionIndex, const DateTime& now);
    void declineOffer(int offerId, const DateTime& now);  // «Вернуть деньги»: сессия отменяется, возврат полный
    // Администратор (Permission::ManageOrders)
    std::vector<const RescheduleOffer*> openOffers() const;
    // Предложения, на которые не ответили до начала сеанса: сессия отменяется, возврат полный. Возвращает число закрытых.
    int processExpiredOffers(const DateTime& now);

private:
    struct FailureContext {
        const Equipment& equipment;
        const std::string& name;
        int roomId;
        bool roomDown;
        const DateTime& now;
        FailureReport& report;
        std::string& summary;
    };
    void handleSession(int sessionId, int equipmentId, FailureContext& context);
    void offerSession(const Session& session, const OrderItem* item, FailureAction& action, FailureContext& context);

    std::vector<OfferOption> findWindows(const Session& s, int brokenRoomId, const DateTime& now) const;
    int findSpare(const Equipment& broken) const;
    double refundShare(const Session& s, double amount, const std::string& why);  // возврат с учётом скидки заказа
    double roomPriceDifference(const Session& s, int oldRoomId, int newRoomId) const;
    void cancelWithRefund(Session& s, const std::string& note, const DateTime& now, const std::string& clientText);
    const RescheduleOffer& ownOpenOffer(int offerId) const;

    Studio& studio_;
    AuthService& auth_;
};
