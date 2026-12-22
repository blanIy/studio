#include "Notification.h"

#include <array>
#include <ostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {
const std::array<NotificationType, 14> kAll = {{
    NotificationType::PAYMENT_CONFIRMED,  NotificationType::ORDER_IN_PROGRESS, NotificationType::ORDER_DONE,
    NotificationType::SESSION_REMINDER,   NotificationType::SESSION_RESCHEDULED, NotificationType::SESSION_CANCELLED,
    NotificationType::SESSION_REASSIGNED, NotificationType::ROOM_CHANGED,      NotificationType::REFUND,
    NotificationType::RESCHEDULE_OFFER,   NotificationType::TASK_ASSIGNED,     NotificationType::NEW_QUEUE_ORDER,
    NotificationType::EQUIPMENT_FAILURE,  NotificationType::OFFER_ANSWERED}};
}

std::string toString(NotificationType t) {
    switch (t) {
        using enum NotificationType;
        case PAYMENT_CONFIRMED: return "PAYMENT_CONFIRMED";
        case ORDER_IN_PROGRESS: return "ORDER_IN_PROGRESS";
        case ORDER_DONE: return "ORDER_DONE";
        case SESSION_REMINDER: return "SESSION_REMINDER";
        case SESSION_RESCHEDULED: return "SESSION_RESCHEDULED";
        case SESSION_CANCELLED: return "SESSION_CANCELLED";
        case SESSION_REASSIGNED: return "SESSION_REASSIGNED";
        case ROOM_CHANGED: return "ROOM_CHANGED";
        case REFUND: return "REFUND";
        case RESCHEDULE_OFFER: return "RESCHEDULE_OFFER";
        case TASK_ASSIGNED: return "TASK_ASSIGNED";
        case NEW_QUEUE_ORDER: return "NEW_QUEUE_ORDER";
        case EQUIPMENT_FAILURE: return "EQUIPMENT_FAILURE";
        case OFFER_ANSWERED: return "OFFER_ANSWERED";
    }
    return "?";
}

std::string notificationTypeLabel(NotificationType t) {
    switch (t) {
        using enum NotificationType;
        case PAYMENT_CONFIRMED: return "Оплата";
        case ORDER_IN_PROGRESS: return "Заказ в работе";
        case ORDER_DONE: return "Заказ готов";
        case SESSION_REMINDER: return "Напоминание";
        case SESSION_RESCHEDULED: return "Сеанс перенесён";
        case SESSION_CANCELLED: return "Сеанс отменён";
        case SESSION_REASSIGNED: return "Смена звукорежиссёра";
        case ROOM_CHANGED: return "Замена зала";
        case REFUND: return "Возврат";
        case RESCHEDULE_OFFER: return "Предложение переноса";
        case TASK_ASSIGNED: return "Новое задание";
        case NEW_QUEUE_ORDER: return "Новый заказ в очереди";
        case EQUIPMENT_FAILURE: return "Поломка оборудования";
        case OFFER_ANSWERED: return "Ответ на предложение";
    }
    return "?";
}

NotificationType notificationTypeFromString(const std::string& s) {
    for (NotificationType t : kAll)
        if (toString(t) == s) return t;
    throw ValidationException("неизвестный тип уведомления: " + s);
}

Notification::Notification(NotificationData data) : d_(std::move(data)) {
    d_.title = util::trim(d_.title);
    d_.text = util::trim(d_.text);
    if (d_.id < 0 || d_.userId <= 0) throw ValidationException("уведомление должно иметь адресата");
    if (d_.title.empty() || util::utf8Length(d_.title) > kMaxTitleLength)
        throw ValidationException("заголовок уведомления должен быть от 1 до 120 символов");
    if (d_.text.empty() || util::utf8Length(d_.text) > kMaxTextLength)
        throw ValidationException("текст уведомления должен быть от 1 до 1000 символов");
    if (d_.orderId < 0 || d_.sessionId < 0 || d_.offerId < 0) throw ValidationException("связанный объект указан неверно");
    if (d_.key.size() > 80) throw ValidationException("ключ уведомления слишком длинный");
}

void Notification::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    d_.id = id;
}

std::string Notification::toRecord() const {
    return "NOTIFICATION|" + std::to_string(d_.id) + "|" + std::to_string(d_.userId) + "|" + d_.createdAt.toString() + "|" +
           toString(d_.type) + "|" + util::escape(d_.title) + "|" + util::escape(d_.text) + "|" +
           std::to_string(d_.orderId) + "|" + std::to_string(d_.sessionId) + "|" + std::to_string(d_.offerId) + "|" +
           (d_.read ? "1" : "0") + "|" + util::escape(d_.key);
}

Notification Notification::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 11) throw ValidationException("запись «NOTIFICATION» должна содержать 11 полей");
    NotificationData d;
    d.id = util::parseInt(f[0], "id");
    d.userId = util::parseInt(f[1], "адресат");
    d.createdAt = DateTime::parse(f[2]);
    d.type = notificationTypeFromString(f[3]);
    d.title = f[4];
    d.text = f[5];
    d.orderId = util::parseInt(f[6], "заказ");
    d.sessionId = util::parseInt(f[7], "сессия");
    d.offerId = util::parseInt(f[8], "предложение");
    if (f[9] != "0" && f[9] != "1") throw ValidationException("флаг «прочитано» должен быть 0 или 1");
    d.read = f[9] == "1";
    d.key = f[10];
    return Notification(std::move(d));
}

std::ostream& Notification::writeTo(std::ostream& os) const {
    const auto& n = *this;
    return os << (n.isRead() ? "  " : "* ") << n.data().createdAt << " | " << n.data().title << " | " << n.data().text;
}
