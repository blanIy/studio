#include "Notification.h"

#include <string_view>
#include <format>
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

namespace {
struct NotificationText { NotificationType type; std::string_view code; std::string_view label; };
constexpr std::array<NotificationText, 14> kNotificationText{{
    {NotificationType::PAYMENT_CONFIRMED, "PAYMENT_CONFIRMED", "Оплата"},
    {NotificationType::ORDER_IN_PROGRESS, "ORDER_IN_PROGRESS", "Заказ в работе"},
    {NotificationType::ORDER_DONE, "ORDER_DONE", "Заказ готов"},
    {NotificationType::SESSION_REMINDER, "SESSION_REMINDER", "Напоминание"},
    {NotificationType::SESSION_RESCHEDULED, "SESSION_RESCHEDULED", "Сеанс перенесён"},
    {NotificationType::SESSION_CANCELLED, "SESSION_CANCELLED", "Сеанс отменён"},
    {NotificationType::SESSION_REASSIGNED, "SESSION_REASSIGNED", "Смена звукорежиссёра"},
    {NotificationType::ROOM_CHANGED, "ROOM_CHANGED", "Замена зала"},
    {NotificationType::REFUND, "REFUND", "Возврат"},
    {NotificationType::RESCHEDULE_OFFER, "RESCHEDULE_OFFER", "Предложение переноса"},
    {NotificationType::TASK_ASSIGNED, "TASK_ASSIGNED", "Новое задание"},
    {NotificationType::NEW_QUEUE_ORDER, "NEW_QUEUE_ORDER", "Новый заказ в очереди"},
    {NotificationType::EQUIPMENT_FAILURE, "EQUIPMENT_FAILURE", "Поломка оборудования"},
    {NotificationType::OFFER_ANSWERED, "OFFER_ANSWERED", "Ответ на предложение"}
}};
static_assert([] {
    for (std::size_t i = 0; i < kNotificationText.size(); ++i)
        if (static_cast<std::size_t>(kNotificationText[i].type) != i) return false;
    return true;
}());
const NotificationText* notificationText(NotificationType type) {
    const auto index = static_cast<std::size_t>(type);
    return index < kNotificationText.size() ? &kNotificationText[index] : nullptr;
}
}  // namespace

std::string toString(NotificationType type) {
    const auto* text = notificationText(type);
    return text ? std::string(text->code) : "?";
}

std::string notificationTypeLabel(NotificationType type) {
    const auto* text = notificationText(type);
    return text ? std::string(text->label) : "?";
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
    return util::buildRecord(
        "NOTIFICATION|",
        d_.id,
        "|",
        d_.userId,
        "|",
        d_.createdAt.toString(),
        "|",
        toString(d_.type),
        "|",
        util::escape(d_.title),
        "|",
        util::escape(d_.text),
        "|",
        d_.orderId,
        "|",
        d_.sessionId,
        "|",
        d_.offerId,
        "|",
        (d_.read ? "1" : "0"),
        "|",
        util::escape(d_.key));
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
