#include "NotificationService.h"

#include <format>
#include <algorithm>

#include "Exceptions.h"
#include "Permissions.h"

NotificationService::NotificationService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

int NotificationService::requireUserId() const {
    auth_.require(Permission::ViewNotifications);
    return auth_.currentUser()->getId();
}

std::vector<const Notification*> NotificationService::mine() const {
    const int userId = requireUserId();
    std::vector<const Notification*> out;
    for (const auto& n : studio_.activity().notifications())
        if (n.getUserId() == userId) out.push_back(&n);
    std::ranges::sort(out, [](const Notification* a, const Notification* b) {
        if (a->data().createdAt != b->data().createdAt) return a->data().createdAt > b->data().createdAt;
        return a->getId() > b->getId();
    });
    return out;
}

std::size_t NotificationService::unreadCount() const {
    const int userId = requireUserId();
    std::size_t n = 0;
    for (const auto& x : studio_.activity().notifications())
        if (x.getUserId() == userId && !x.isRead()) ++n;
    return n;
}

void NotificationService::markRead(int notificationId) {
    const int userId = requireUserId();
    Notification& n = studio_.activity().notificationMutable(notificationId);
    if (n.getUserId() != userId) throw PermissionDeniedException("чужое уведомление");
    n.markRead();
}

void NotificationService::markAllRead() {
    const int userId = requireUserId();
    for (const auto& x : studio_.activity().notifications())
        if (x.getUserId() == userId && !x.isRead()) studio_.activity().notificationMutable(x.getId()).markRead();
}

int NotificationService::generateReminders(const DateTime& now) {
    const int userId = requireUserId();
    studio_.activity().noteTime(now);
    const User& user = *auth_.currentUser();
    if (user.getRole() == Role::ADMIN) return 0;
    const long long from = now.toMinutes();
    const long long to = from + static_cast<long long>(kReminderHours) * 60;
    int created = 0;
    for (const auto& s : studio_.queries().sessions()) {
        if (s->status() != SessionStatus::CONFIRMED) continue;
        const long long start = s->start().toMinutes();
        if (start <= from || start > to) continue;
        if (const bool mine = user.getRole() == Role::CLIENT ? s->clientId() == user.getLinkedPersonId()
                                                         : s->engineerId() == user.getLinkedPersonId();
            !mine) continue;
        NotificationData d;
        d.createdAt = now;
        d.type = NotificationType::SESSION_REMINDER;
        d.title = "Напоминание о сеансе";
        d.text = "Скоро: " + studio_.activity().describeSession(*s) + ".";
        d.sessionId = s->getId();
        d.key = std::format("reminder:{}:{}", std::to_string(s->getId()), std::to_string(start));
        const OrderItem* item = studio_.orderOps().orderItemOfSession(s->getId());
        d.orderId = item ? item->getOrderId() : 0;
        created += static_cast<int>(studio_.activity().notifyUser(userId, std::move(d)).size());
    }
    return created;
}
