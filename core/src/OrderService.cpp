#include "OrderService.h"

#include <format>
#include <algorithm>

#include "Exceptions.h"
#include "Permissions.h"

OrderService::OrderService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

std::vector<const Order*> OrderService::myOrders() const {
    auth_.require(Permission::ViewOwnOrders);
    const User* u = auth_.currentUser();
    if (u == nullptr || u->getRole() != Role::CLIENT) throw PermissionDeniedException("заказы доступны только клиентам");
    std::vector<const Order*> out;
    for (const auto& o : studio_.queries().orders())
        if (o.getClientId() == u->getLinkedPersonId() && o.getStatus() == OrderStatus::PAID) out.push_back(&o);
    std::ranges::sort(out, [](const Order* a, const Order* b) {
        if (a->getCreatedAt() != b->getCreatedAt()) return a->getCreatedAt() > b->getCreatedAt();
        return a->getId() > b->getId();
    });
    return out;
}

std::vector<const OrderItem*> OrderService::queue() const {
    auth_.require(Permission::ManageOrders);
    std::vector<const OrderItem*> out;
    for (const auto& i : studio_.queries().orderItems()) {
        const OrderItemData& d = i.data();
        if (!d.hasSlot && (d.status == OrderItemStatus::PAID || d.status == OrderItemStatus::IN_PROGRESS)) out.push_back(&i);
    }
    std::ranges::sort(out, [](const OrderItem* a, const OrderItem* b) {
        if (a->data().createdAt != b->data().createdAt) return a->data().createdAt < b->data().createdAt;
        return a->getId() < b->getId();
    });
    return out;
}

std::vector<const OrderItem*> OrderService::allPaidItems() const {
    auth_.require(Permission::ManageOrders);
    std::vector<const OrderItem*> out;
    for (const auto& i : studio_.queries().orderItems())
        if (!i.isUnpaid()) out.push_back(&i);
    std::ranges::sort(out, [](const OrderItem* a, const OrderItem* b) {
        if (a->data().createdAt != b->data().createdAt) return a->data().createdAt > b->data().createdAt;
        return a->getId() > b->getId();
    });
    return out;
}

void OrderService::assignExecutor(int itemId, int engineerId) {
    auth_.require(Permission::ManageOrders);
    OrderItem& item = studio_.orderOps().orderItemMutable(itemId);
    const SoundEngineer& eng = studio_.queries().engineers().get(engineerId);
    const Service& svc = *studio_.catalog().services().get(item.data().serviceId);
    for (Skill s : kAllSkills)
        if (svc.requiredSkills().has(s) && !eng.hasSkill(s))
            throw ConstraintViolationException("у звукорежиссёра нет нужного умения: " + skillLabel(s));
    item.assignExecutor(engineerId);
    studio_.activity().audit(AuditCategory::ORDERS, std::format("Позиция #{} «{}»: назначен исполнитель {}", std::to_string(itemId), item.data().serviceName, eng.getName()));
    studio_.activity().notifyEngineer(engineerId, NotificationType::TASK_ASSIGNED, "Новое задание",
                           std::format("«{}», заказ #{}.", item.data().serviceName, std::to_string(item.getOrderId())),
                           NotificationLinks{item.getOrderId(), 0, 0});
}

void OrderService::updateTaskBrief(int itemId, std::string comment, std::string deadline) {
    auth_.require(Permission::ManageOrders);
    OrderItem& item = studio_.orderOps().orderItemMutable(itemId);
    if (item.data().hasSlot || (item.status() != OrderItemStatus::PAID && item.status() != OrderItemStatus::IN_PROGRESS))
        throw ConstraintViolationException("редактировать можно только активное задание без слота");
    auto data = item.data();
    data.details[DetailKey::kComment] = std::move(comment);
    data.details[DetailKey::kDeadline] = std::move(deadline);
    OrderItem updated(std::move(data));
    item = std::move(updated);
}

void OrderService::adminFinish(int itemId, const DateTime& now) {
    auth_.require(Permission::ManageOrders);
    OrderItem& item = studio_.orderOps().orderItemMutable(itemId);
    if (item.data().hasSlot) throw ConstraintViolationException("запись в расписании завершается по сессии");
    studio_.activity().noteTime(now);
    item.finish(now);
    studio_.activity().audit(AuditCategory::ORDERS, std::format("Администратор завершил позицию #{} «{}»", std::to_string(itemId), item.data().serviceName));
    studio_.activity().notifyClient(item.getClientId(), NotificationType::ORDER_DONE, "Заказ готов",
                         "Услуга «" + item.data().serviceName + "» выполнена.", NotificationLinks{item.getOrderId(), 0, 0});
}

int OrderService::requireEngineer() const {
    auth_.require(Permission::WorkOnOrders);
    const User* u = auth_.currentUser();
    if (u == nullptr || u->getRole() != Role::ENGINEER) throw PermissionDeniedException("задания доступны только звукорежиссёрам");
    return u->getLinkedPersonId();
}

OrderItem& OrderService::ownTask(int itemId) {
    const int engineerId = requireEngineer();
    OrderItem& item = studio_.orderOps().orderItemMutable(itemId);
    if (item.data().engineerId != engineerId) throw PermissionDeniedException("задание назначено другому исполнителю");
    return item;
}

std::vector<const OrderItem*> OrderService::myTasks() const {
    const int engineerId = requireEngineer();
    std::vector<const OrderItem*> out;
    for (const auto& i : studio_.queries().orderItems())
        if (!i.data().hasSlot && i.data().engineerId == engineerId) out.push_back(&i);
    const auto done = [](const OrderItem* i) { return i->status() == OrderItemStatus::DONE; };
    std::ranges::sort(out, [&done](const OrderItem* a, const OrderItem* b) {
        if (done(a) != done(b)) return !done(a);
        if (a->data().createdAt != b->data().createdAt) return a->data().createdAt < b->data().createdAt;
        return a->getId() < b->getId();
    });
    return out;
}

void OrderService::startWork(int itemId) {
    OrderItem& item = ownTask(itemId);
    item.start();
    studio_.activity().audit(AuditCategory::ORDERS, std::format("Позиция #{} «{}» взята в работу", std::to_string(itemId), item.data().serviceName));
    studio_.activity().notifyClient(item.getClientId(), NotificationType::ORDER_IN_PROGRESS, "Заказ в работе",
                         "Услуга «" + item.data().serviceName + "» взята в работу.", NotificationLinks{item.getOrderId(), 0, 0});
}

void OrderService::finishWork(int itemId, const DateTime& now) {
    OrderItem& item = ownTask(itemId);
    studio_.activity().noteTime(now);
    item.finish(now);
    studio_.activity().audit(AuditCategory::ORDERS, std::format("Позиция #{} «{}» выполнена", std::to_string(itemId), item.data().serviceName));
    studio_.activity().notifyClient(item.getClientId(), NotificationType::ORDER_DONE, "Заказ готов",
                         "Услуга «" + item.data().serviceName + "» выполнена.", NotificationLinks{item.getOrderId(), 0, 0});
}

std::string OrderService::statusText(const OrderItem& item, const DateTime& now) const {
    using enum OrderItemStatus;
    const OrderItemData& d = item.data();
    if (!d.hasSlot || d.sessionId == 0 || d.status == UNPAID) return statusLabel(d.status);
    if (d.status == REFUNDED || d.status == AWAITING_CLIENT) return statusLabel(d.status);
    const Session& s = *studio_.queries().sessions().get(d.sessionId);
    std::string text;
    if (s.status() == SessionStatus::CANCELLED) text = "Отменено";
    else if (!(s.end() > now)) text = "Выполнено";
    else if (!(s.start() > now)) text = "В процессе";
    else text = "Запись назначена";
    if (s.adminAction() != AdminAction::NONE) text += " (" + adminActionLabel(s.adminAction()) + ")";
    return text;
}
