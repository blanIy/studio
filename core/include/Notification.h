#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"

enum class NotificationType {
    PAYMENT_CONFIRMED,   // клиент: оплата подтверждена
    ORDER_IN_PROGRESS,   // клиент: заказ взят в работу
    ORDER_DONE,          // клиент: заказ готов
    SESSION_REMINDER,    // клиент и звукорежиссёр: напоминание за 24 часа
    SESSION_RESCHEDULED, // сеанс перенесён
    SESSION_CANCELLED,   // сеанс отменён
    SESSION_REASSIGNED,  // сменился звукорежиссёр
    ROOM_CHANGED,        // клиент: заменён зал
    REFUND,              // клиент: возврат (в том числе условный)
    RESCHEDULE_OFFER,    // клиент: предложение переноса при поломке
    TASK_ASSIGNED,       // звукорежиссёр: назначено задание или сеанс
    NEW_QUEUE_ORDER,     // админ: новый заказ без времени в очереди
    EQUIPMENT_FAILURE,   // админ: сообщение о поломке и итог обработки
    OFFER_ANSWERED       // админ: ответ клиента на предложение или его истечение
};

std::string toString(NotificationType t);
std::string notificationTypeLabel(NotificationType t);
NotificationType notificationTypeFromString(const std::string& s);

struct NotificationData {
    int id = 0;
    int userId = 0;
    DateTime createdAt;
    NotificationType type = NotificationType::PAYMENT_CONFIRMED;
    std::string title;
    std::string text;
    int orderId = 0;
    int sessionId = 0;
    int offerId = 0;
    bool read = false;
    std::string key;  // непустой ключ («сеанс + тип») исключает дубликаты для одного пользователя
};

class Notification {
public:
    static constexpr std::size_t kMaxTitleLength = 120;
    static constexpr std::size_t kMaxTextLength = 1000;

    Notification() = default;
    explicit Notification(NotificationData data);

    int getId() const { return d_.id; }
    int getUserId() const { return d_.userId; }
    const NotificationData& data() const { return d_; }
    bool isRead() const { return d_.read; }

    void setId(int id);
    void markRead() { d_.read = true; }

    std::string toRecord() const;
    static Notification fromFields(const std::vector<std::string>& f);
    bool operator==(const Notification& o) const { return d_.id == o.d_.id; }

private:
    NotificationData d_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Notification& n) { return n.writeTo(os); }
};

