#pragma once
#include <string>

#include "User.h"

enum class Permission {
    ManageUsers,
    ManageClients,
    ManageStaff,
    ManageRooms,
    ManageEquipment,
    ManageProjects,
    PlanSessions,
    ConfirmSessions,
    ViewAllSchedule,
    ViewOwnSchedule,
    ViewReports,
    ManageInvoices,
    RequestBooking,
    ViewOwnProjects,
    ReportEquipmentState,
    UploadTracks,
    ListenOwnTracks,
    ListenAllTracks,
    DeleteTracks,
    PurchaseServices,   // клиент: корзина и оплата
    ViewOwnOrders,      // клиент: свои заказы и «Мои записи»
    UploadOrderFiles,   // клиент: файлы к заказу
    ManageCatalog,      // админ: каталог услуг и тарифы
    ManageOrders,       // админ: очередь заказов, назначение исполнителей
    WorkOnOrders,       // звукорежиссёр: свои задания
    ViewOwnPayroll,     // звукорежиссёр: свои начисления
    ViewPayroll,        // админ: ведомость оплаты труда
    ViewNotifications,  // все роли
    ViewAuditLog        // админ: журнал действий студии
};

std::string permissionLabel(Permission p);
bool can(Role role, Permission perm);
void require(Role role, Permission perm);