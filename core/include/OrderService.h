#pragma once
#include <string>
#include <vector>

#include "AuthService.h"
#include "Order.h"
#include "Studio.h"

// Работа с оплаченными заказами: очередь администратора, задания звукорежиссёра, история клиента.
// Позиции со слотом выполняются сессией, поэтому в очередь и в задания попадают только позиции без слота.
class OrderService {
public:
    OrderService(Studio& studio, AuthService& auth);

    // Клиент (Permission::ViewOwnOrders)
    std::vector<const Order*> myOrders() const;  // оплаченные заказы, новые первыми

    // Администратор (Permission::ManageOrders)
    std::vector<const OrderItem*> queue() const;          // оплаченные позиции без слота и без завершения, старые первыми
    std::vector<const OrderItem*> allPaidItems() const;   // все оплаченные позиции, новые первыми
    void assignExecutor(int itemId, int engineerId);      // нужны все умения услуги
    void updateTaskBrief(int itemId, std::string comment, std::string deadline);
    void adminFinish(int itemId, const DateTime& now);    // например, дистрибуция без исполнителя

    // Звукорежиссёр (Permission::WorkOnOrders)
    std::vector<const OrderItem*> myTasks() const;  // назначенные ему позиции, не завершённые первыми
    void startWork(int itemId);
    void finishWork(int itemId, const DateTime& now);

    // Статус для показа клиенту: у слотовой позиции берётся из сессии, у остальных из самой позиции
    std::string statusText(const OrderItem& item, const DateTime& now) const;

private:
    int requireEngineer() const;
    OrderItem& ownTask(int itemId);

    Studio& studio_;
    AuthService& auth_;
};
