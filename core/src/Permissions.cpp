#include "Permissions.h"

#include "Exceptions.h"

std::string permissionLabel(Permission p) {
    switch (p) {
        using enum Permission;
    case ManageUsers: return "управление пользователями";
    case ManageClients: return "управление клиентами";
    case ManageStaff: return "управление персоналом";
    case ManageRooms: return "управление залами";
    case ManageEquipment: return "управление оборудованием";
    case ManageProjects: return "управление проектами";
    case PlanSessions: return "планирование сессий";
    case ConfirmSessions: return "подтверждение сессий";
    case ViewAllSchedule: return "просмотр общего расписания";
    case ViewOwnSchedule: return "просмотр своего расписания";
    case ViewReports: return "просмотр отчётов и статистики";
    case ManageInvoices: return "управление счетами";
    case RequestBooking: return "подача заявки на бронирование";
    case ViewOwnProjects: return "просмотр своих проектов";
    case ReportEquipmentState: return "изменение состояния оборудования";
    case UploadTracks: return "загрузка треков";
    case ListenOwnTracks: return "прослушивание доступных треков";
    case ListenAllTracks: return "прослушивание всех треков";
    case DeleteTracks: return "удаление треков";
    case PurchaseServices: return "покупка услуг";
    case ViewOwnOrders: return "просмотр своих заказов";
    case UploadOrderFiles: return "загрузка файлов к заказу";
    case ManageCatalog: return "управление каталогом услуг";
    case ManageOrders: return "управление заказами";
    case WorkOnOrders: return "работа над заданиями";
    case ViewOwnPayroll: return "просмотр своих начислений";
    case ViewPayroll: return "просмотр ведомости оплаты труда";
    case ViewNotifications: return "просмотр уведомлений";
    case ViewAuditLog: return "просмотр журнала действий";
    }
    return "неизвестная операция";
}

bool can(Role role, Permission perm) {
    switch (role) {
        using enum Permission;
    case Role::ADMIN:
        return true;
    case Role::ENGINEER:
        switch (perm) {
        case ViewOwnSchedule:
        case ViewAllSchedule:
        case ManageProjects:
        case ReportEquipmentState:
        case UploadTracks:
        case ListenOwnTracks:
        case WorkOnOrders:
        case ViewOwnPayroll:
        case ViewNotifications:
            return true;
        default:
            return false;
        }
    case Role::CLIENT:
        switch (perm) {
        case RequestBooking:
        case ViewOwnSchedule:
        case ViewOwnProjects:
        case ListenOwnTracks:
        case PurchaseServices:
        case ViewOwnOrders:
        case UploadOrderFiles:
        case ViewNotifications:
            return true;
        default:
            return false;
        }
    }
    return false;
}

void require(Role role, Permission perm) {
    if (!can(role, perm)) {
        throw PermissionDeniedException(permissionLabel(perm));
    }
}