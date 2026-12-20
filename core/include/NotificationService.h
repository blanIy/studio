#pragma once
#include <vector>

#include "AuthService.h"
#include "Notification.h"
#include "Studio.h"

// Уведомления текущего пользователя. Создаёт их ядро (оплата, заказы, правки расписания, поломки),
// здесь только чтение, отметка «прочитано» и напоминания при входе.
class NotificationService {
public:
    static constexpr int kReminderHours = 24;

    NotificationService(Studio& studio, AuthService& auth);

    std::vector<const Notification*> mine() const;  // новые первыми (Permission::ViewNotifications)
    std::size_t unreadCount() const;
    void markRead(int notificationId);              // только своё
    void markAllRead();
    // Напоминания о сеансах в ближайшие 24 часа для текущего клиента или звукорежиссёра.
    // Вызывается при входе (без таймеров); повторный вызов дубликатов не создаёт. Возвращает число новых.
    int generateReminders(const DateTime& now);

private:
    int requireUserId() const;

    Studio& studio_;
    AuthService& auth_;
};
