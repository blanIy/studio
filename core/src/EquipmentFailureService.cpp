#include "EquipmentFailureService.h"

#include <algorithm>

#include "Exceptions.h"
#include "Permissions.h"
#include "Utils.h"

namespace {

bool rents(const Session& s, int equipmentId) {
    const auto& ids = s.rentedEquipmentIds();
    return std::find(ids.begin(), ids.end(), equipmentId) != ids.end();
}

}  // namespace

EquipmentFailureService::EquipmentFailureService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

FailureReport EquipmentFailureService::reportBroken(int equipmentId, const DateTime& now) {
    auth_.require(Permission::ReportEquipmentState);
    studio_.noteTime(now);
    studio_.reportBroken(equipmentId);
    return handle(equipmentId, now);
}

int EquipmentFailureService::findSpare(const Equipment& broken) const {
    for (const auto& e : studio_.equipment()) {
        if (e.getId() == broken.getId() || !e.isWorking() || e.getType() != broken.getType()) continue;
        if (studio_.roomOfEquipment(e.getId()) != 0) continue;
        return e.getId();
    }
    return 0;
}

double EquipmentFailureService::refundShare(const Session& s, double amount, const std::string& why) {
    const OrderItem* found = studio_.orderItemOfSession(s.getId());
    if (found == nullptr || amount <= 0.0) return 0.0;
    OrderItem& item = studio_.orderItemMutable(found->getId());
    if (item.status() != OrderItemStatus::PAID && item.status() != OrderItemStatus::AWAITING_CLIENT) return 0.0;
    const double discount = studio_.orders().get(item.getOrderId()).getDiscountPercent();
    const double share = roundMoney(amount * (1.0 - discount / 100.0));
    const double room = roundMoney(item.data().price - item.data().refundedAmount);
    const double value = std::min(share, room);
    if (value <= 0.0) return 0.0;
    item.addRefund(value);
    studio_.audit(AuditCategory::FAILURE, "Условный возврат " + util::formatMoney(value) + " по позиции #" +
                                              std::to_string(item.getId()) + ": " + why);
    return value;
}

double EquipmentFailureService::roomPriceDifference(const Session& s, int oldRoomId, int newRoomId) const {
    const StudioRoom& a = studio_.rooms().get(oldRoomId);
    const StudioRoom& b = studio_.rooms().get(newRoomId);
    double oldRate = 0.0;
    double newRate = 0.0;
    switch (s.type()) {
        case SessionType::RECORDING:
        case SessionType::REHEARSAL:
            oldRate = a.getRecordingRatePerHour();
            newRate = b.getRecordingRatePerHour();
            break;
        case SessionType::RENTAL:
            oldRate = a.getRentalRatePerHour();
            newRate = b.getRentalRatePerHour();
            break;
        default:
            break;  // сведение и мастеринг стоят за трек и от зала не зависят
    }
    return std::max(0.0, (oldRate - newRate) * s.durationHours());
}

std::vector<OfferOption> EquipmentFailureService::findWindows(const Session& s, int brokenRoomId,
                                                              const DateTime& now) const {
    SlotOptions opt;
    opt.skill = requiredSkill(s.type());
    opt.clientId = s.clientId();
    opt.ignoreSessionId = s.getId();
    std::vector<OfferOption> all;
    const long long day0 = s.start().dayStart().toMinutes();
    for (int offset = 0; offset <= kOfferWindowDays; ++offset) {
        const DateTime day = DateTime::fromMinutes(day0 + static_cast<long long>(offset) * 24 * 60);
        for (const auto& room : studio_.rooms()) {
            if (room.getId() == brokenRoomId || !studio_.roomIsUsable(room.getId())) continue;
            for (const DateTime& slot : studio_.freeSlots(room.getId(), s.engineerId(), day, s.durationHours(), opt))
                if (slot > now) all.push_back({room.getId(), slot});
        }
    }
    std::sort(all.begin(), all.end(), [](const OfferOption& a, const OfferOption& b) {
        if (a.start != b.start) return a.start < b.start;
        return a.roomId < b.roomId;
    });
    if (all.size() > RescheduleOffer::kMaxOptions) all.resize(RescheduleOffer::kMaxOptions);
    return all;
}

FailureReport EquipmentFailureService::handle(int equipmentId, const DateTime& now) {
    studio_.noteTime(now);
    const Equipment& eq = studio_.equipment().get(equipmentId);
    if (eq.isWorking()) throw ConstraintViolationException("оборудование «" + eq.getModel() + "» исправно");
    FailureReport report;
    report.equipmentId = equipmentId;
    const std::string name = eq.getModel();
    const int roomId = studio_.roomOfEquipment(equipmentId);
    const bool roomDown = eq.isCritical() && roomId != 0;

    std::vector<int> affected;
    for (const auto& s : studio_.sessions()) {
        if (s->status() != SessionStatus::CONFIRMED || !(s->start() > now)) continue;
        if ((roomDown && s->roomId() == roomId) || rents(*s, equipmentId)) affected.push_back(s->getId());
    }
    std::sort(affected.begin(), affected.end(), [this](int a, int b) {
        const Session& x = *studio_.sessions().get(a);
        const Session& y = *studio_.sessions().get(b);
        return x.start() != y.start() ? x.start() < y.start() : a < b;
    });
    report.sessionsAffected = static_cast<int>(affected.size());
    studio_.audit(AuditCategory::FAILURE, "Поломка оборудования #" + std::to_string(equipmentId) + " «" + name +
                                              "». Затронуто будущих сессий: " + std::to_string(affected.size()));

    if (affected.empty()) {
        FailureAction a;
        a.kind = FailureAction::Kind::NO_IMPACT;
        a.text = "Будущие сессии не затронуты.";
        report.actions.push_back(a);
        studio_.notifyAdmins(NotificationType::EQUIPMENT_FAILURE, "Поломка: " + name,
                             "Оборудование отправлено в ремонт. Будущие сессии не затронуты.");
        return report;
    }

    // Уровень 1: замена запасным из склада
    if (const int spare = findSpare(eq); spare != 0) {
        if (roomId != 0) {
            studio_.uninstallEquipment(roomId, equipmentId);
            studio_.installEquipment(roomId, spare);
        }
        for (int sid : affected)
            if (rents(*studio_.sessions().get(sid), equipmentId))
                studio_.sessionMutable(sid).replaceRentedEquipment(equipmentId, spare);
        FailureAction a;
        a.kind = FailureAction::Kind::EQUIPMENT_REPLACED;
        a.spareId = spare;
        a.roomId = roomId;
        a.text = "Заменено запасным «" + studio_.equipment().get(spare).getModel() + "».";
        report.actions.push_back(a);
        studio_.audit(AuditCategory::FAILURE, "«" + name + "» заменено запасным #" + std::to_string(spare) +
                                                  "; сессии клиентов сохранены");
        studio_.notifyAdmins(NotificationType::EQUIPMENT_FAILURE, "Поломка: " + name,
                             "Оборудование заменено запасным «" + studio_.equipment().get(spare).getModel() +
                                 "». Затронуто сессий: " + std::to_string(affected.size()) + ", клиенты ничего не заметят.");
        return report;
    }

    // Запасного нет: решаем по каждой сессии
    std::string summary;
    for (int sid : affected) {
        Session& s = studio_.sessionMutable(sid);
        const OrderItem* item = studio_.orderItemOfSession(sid);
        const int orderId = item ? item->getOrderId() : 0;
        FailureAction action;
        action.sessionId = sid;

        if (!(roomDown && s.roomId() == roomId)) {
            // Уровень 2а: неисправная арендованная позиция снимается с условным возвратом
            s.removeRentedEquipment(equipmentId);
            action.kind = FailureAction::Kind::RENTAL_REMOVED;
            action.refund = refundShare(s, eq.getRentalFee(), "снята арендованная позиция «" + name + "»");
            std::string text = "Арендованное оборудование «" + name + "» неисправно и снято с аренды.";
            if (action.refund > 0.0) text += " Возвращено " + util::formatMoney(action.refund) + ".";
            studio_.notifyClient(s.clientId(), NotificationType::REFUND, "Изменение в вашей записи",
                                 text, orderId, sid);
            action.text = text;
            report.actions.push_back(action);
            summary += "\n- сессия #" + std::to_string(sid) + ": снята арендованная позиция";
            continue;
        }

        // Уровень 2б: свободный зал на то же время
        int newRoom = 0;
        for (const auto& room : studio_.rooms()) {
            if (room.getId() == roomId || !studio_.roomIsUsable(room.getId())) continue;
            if (!studio_.slotIsFree(room.getId(), 0, s.start(), s.durationHours())) continue;
            newRoom = room.getId();
            break;
        }
        if (newRoom != 0) {
            const std::vector<int> dropped = studio_.moveSession(
                sid, newRoom, s.start(), AdminAction::ROOM_CHANGED, "неисправно оборудование «" + name + "»");
            double refund = refundShare(s, roomPriceDifference(s, roomId, newRoom), "разница в цене зала");
            for (int eqId : dropped)
                refund += refundShare(s, studio_.equipment().get(eqId).getRentalFee(), "оборудование недоступно в новом зале");
            action.kind = FailureAction::Kind::ROOM_CHANGED;
            action.roomId = newRoom;
            action.refund = roundMoney(refund);
            std::string text = "Из-за неисправности оборудования ваша запись перенесена в «" +
                               studio_.rooms().get(newRoom).getName() + "» на то же время.";
            if (action.refund > 0.0) text += " Возвращено " + util::formatMoney(action.refund) + ".";
            studio_.notifySessionChange(s, NotificationType::ROOM_CHANGED, "Замена зала", text, now);
            action.text = text;
            report.actions.push_back(action);
            summary += "\n- сессия #" + std::to_string(sid) + ": перенесена в зал #" + std::to_string(newRoom);
            continue;
        }

        // Уровень 3: предложение клиенту
        RescheduleOfferData d;
        d.sessionId = sid;
        d.itemId = item ? item->getId() : 0;
        d.clientId = s.clientId();
        d.createdAt = now;
        d.options = findWindows(s, roomId, now);
        d.reason = "Неисправно оборудование «" + name + "», зал недоступен";
        const int offerId = studio_.addOffer(RescheduleOffer(std::move(d)));
        if (item && studio_.orderItems().get(item->getId()).status() == OrderItemStatus::PAID)
            studio_.orderItemMutable(item->getId()).markAwaitingClient();
        const RescheduleOffer& offer = studio_.offers().get(offerId);
        std::string text = "К сожалению, зал на ваше время недоступен: неисправно оборудование «" + name + "».";
        if (offer.data().options.empty()) {
            text += " Свободных окон в ближайшие дни не нашлось: вы можете вернуть деньги.";
        }
        else {
            text += " Выберите новое время:";
            for (const OfferOption& o : offer.data().options)
                text += "\n" + o.start.toString() + ", " + studio_.rooms().get(o.roomId).getName();
            text += "\nили верните деньги. Ответьте до начала сеанса.";
        }
        studio_.notifyClient(s.clientId(), NotificationType::RESCHEDULE_OFFER, "Нужно ваше решение", text, orderId, sid,
                             offerId);
        action.kind = FailureAction::Kind::OFFER_CREATED;
        action.offerId = offerId;
        action.text = text;
        report.actions.push_back(action);
        summary += "\n- сессия #" + std::to_string(sid) + ": клиенту отправлено предложение";
        studio_.audit(AuditCategory::FAILURE, "Сессия #" + std::to_string(sid) + ": клиенту #" +
                                                  std::to_string(s.clientId()) + " отправлено предложение #" +
                                                  std::to_string(offerId));
    }
    studio_.notifyAdmins(NotificationType::EQUIPMENT_FAILURE, "Поломка: " + name,
                         "Запасного оборудования нет. Затронуто сессий: " + std::to_string(affected.size()) + "." + summary);
    return report;
}

const RescheduleOffer& EquipmentFailureService::ownOpenOffer(int offerId) const {
    auth_.require(Permission::ViewOwnOrders);
    const User* u = auth_.currentUser();
    if (u == nullptr || u->getRole() != Role::CLIENT) throw PermissionDeniedException("предложения доступны только клиентам");
    const RescheduleOffer& offer = studio_.offers().get(offerId);
    if (offer.data().clientId != u->getLinkedPersonId()) throw PermissionDeniedException("чужое предложение");
    if (!offer.isOpen())
        throw InvalidStatusTransitionException(offerStatusLabel(offer.data().status), "ответ на предложение");
    return offer;
}

std::vector<const RescheduleOffer*> EquipmentFailureService::myOffers() const {
    auth_.require(Permission::ViewOwnOrders);
    const User* u = auth_.currentUser();
    if (u == nullptr || u->getRole() != Role::CLIENT) throw PermissionDeniedException("предложения доступны только клиентам");
    std::vector<const RescheduleOffer*> out;
    for (const auto& o : studio_.offers())
        if (o.data().clientId == u->getLinkedPersonId()) out.push_back(&o);
    std::sort(out.begin(), out.end(), [](const RescheduleOffer* a, const RescheduleOffer* b) { return a->getId() > b->getId(); });
    return out;
}

std::vector<const RescheduleOffer*> EquipmentFailureService::openOffers() const {
    auth_.require(Permission::ManageOrders);
    std::vector<const RescheduleOffer*> out;
    for (const auto& o : studio_.offers())
        if (o.isOpen()) out.push_back(&o);
    return out;
}

void EquipmentFailureService::cancelWithRefund(Session& s, const std::string& note, const DateTime& now,
                                               const std::string& clientText) {
    s.cancel();
    s.markAdminAction(AdminAction::CANCELLED, note);
    double refunded = 0.0;
    int orderId = 0;
    if (const OrderItem* found = studio_.orderItemOfSession(s.getId())) {
        OrderItem& item = studio_.orderItemMutable(found->getId());
        orderId = item.getOrderId();
        if (item.status() == OrderItemStatus::PAID || item.status() == OrderItemStatus::AWAITING_CLIENT) {
            refunded = roundMoney(item.data().price - item.data().refundedAmount);
            item.refundFully();
        }
    }
    std::string text = clientText;
    if (refunded > 0.0) text += " Возвращено " + util::formatMoney(refunded) + ".";
    studio_.notifyClient(s.clientId(), NotificationType::REFUND, "Возврат средств", text, orderId, s.getId());
    if (s.engineerId() != 0)
        studio_.notifyEngineer(s.engineerId(), NotificationType::SESSION_CANCELLED, "Сеанс отменён",
                               studio_.describeSession(s) + ": " + note, orderId, s.getId());
    (void)now;
}

void EquipmentFailureService::acceptOffer(int offerId, int optionIndex, const DateTime& now) {
    ownOpenOffer(offerId);
    studio_.noteTime(now);
    RescheduleOffer& offer = studio_.offerMutable(offerId);
    if (optionIndex < 0 || optionIndex >= static_cast<int>(offer.data().options.size()))
        throw ValidationException("такого варианта времени нет");
    Session& s = studio_.sessionMutable(offer.data().sessionId);
    if (!(s.start() > now)) throw ConstraintViolationException("время сеанса уже прошло");
    const OfferOption option = offer.data().options[static_cast<std::size_t>(optionIndex)];
    const int oldRoom = s.roomId();
    // Занято ли окно за это время, проверит перенос: тогда сессия и предложение не меняются
    const std::vector<int> dropped = studio_.moveSession(s.getId(), option.roomId, option.start, AdminAction::RESCHEDULED,
                                                         "перенос по выбору клиента после поломки оборудования");
    for (int eqId : dropped)
        refundShare(s, studio_.equipment().get(eqId).getRentalFee(), "оборудование недоступно в новом зале");
    refundShare(s, roomPriceDifference(s, oldRoom, option.roomId), "разница в цене зала");
    offer.accept(optionIndex);
    if (const OrderItem* found = studio_.orderItemOfSession(s.getId()))
        if (found->status() == OrderItemStatus::AWAITING_CLIENT) studio_.orderItemMutable(found->getId()).resumeAfterOffer();
    studio_.audit(AuditCategory::FAILURE, "Клиент принял предложение #" + std::to_string(offerId) + ": сессия #" +
                                              std::to_string(s.getId()) + " перенесена на " + option.start.toString());
    studio_.notifyAdmins(NotificationType::OFFER_ANSWERED, "Клиент выбрал новое время",
                         "Сессия #" + std::to_string(s.getId()) + " перенесена: " + studio_.describeSession(s) + ".",
                         0, s.getId(), offerId);
    if (s.engineerId() != 0)
        studio_.notifyEngineer(s.engineerId(), NotificationType::SESSION_RESCHEDULED, "Сеанс перенесён",
                               studio_.describeSession(s), 0, s.getId());
}

void EquipmentFailureService::declineOffer(int offerId, const DateTime& now) {
    ownOpenOffer(offerId);
    studio_.noteTime(now);
    RescheduleOffer& offer = studio_.offerMutable(offerId);
    Session& s = studio_.sessionMutable(offer.data().sessionId);
    cancelWithRefund(s, "возврат по желанию клиента из-за поломки оборудования", now, "Сеанс отменён по вашему решению.");
    offer.refund();
    studio_.audit(AuditCategory::FAILURE, "Клиент отказался от переноса по предложению #" + std::to_string(offerId) +
                                              ": сессия #" + std::to_string(s.getId()) + " отменена, деньги возвращены");
    studio_.notifyAdmins(NotificationType::OFFER_ANSWERED, "Клиент вернул деньги",
                         "Сессия #" + std::to_string(s.getId()) + " отменена по решению клиента.", 0, s.getId(), offerId);
}

int EquipmentFailureService::processExpiredOffers(const DateTime& now) {
    studio_.noteTime(now);
    int closed = 0;
    std::vector<int> ids;
    for (const auto& o : studio_.offers())
        if (o.isOpen()) ids.push_back(o.getId());
    for (int id : ids) {
        RescheduleOffer& offer = studio_.offerMutable(id);
        Session& s = studio_.sessionMutable(offer.data().sessionId);
        if (s.start() > now) continue;
        if (s.status() == SessionStatus::CONFIRMED)
            cancelWithRefund(s, "клиент не ответил на предложение до начала сеанса", now,
                             "Вы не ответили на предложение до начала сеанса, запись отменена.");
        offer.expire();
        studio_.audit(AuditCategory::FAILURE, "Предложение #" + std::to_string(id) + " истекло: сессия #" +
                                                  std::to_string(s.getId()) + " отменена, деньги возвращены");
        studio_.notifyAdmins(NotificationType::OFFER_ANSWERED, "Предложение истекло",
                             "Клиент не ответил: сессия #" + std::to_string(s.getId()) + " отменена, возврат выполнен.", 0,
                             s.getId(), id);
        ++closed;
    }
    return closed;
}
