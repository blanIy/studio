#include "Permissions.h"

#include "Exceptions.h"

std::string permissionLabel(Permission p) {
    switch (p) {
    case Permission::ManageUsers: return "управление пользователями";
    case Permission::ManageClients: return "управление клиентами";
    case Permission::ManageStaff: return "управление персоналом";
    case Permission::ManageRooms: return "управление залами";
    case Permission::ManageEquipment: return "управление оборудованием";
    case Permission::ManageProjects: return "управление проектами";
    case Permission::PlanSessions: return "планирование сессий";
    case Permission::ConfirmSessions: return "подтверждение сессий";
    case Permission::ViewAllSchedule: return "просмотр общего расписания";
    case Permission::ViewOwnSchedule: return "просмотр своего расписания";
    case Permission::ViewReports: return "просмотр отчётов и статистики";
    case Permission::ManageInvoices: return "управление счетами";
    case Permission::RequestBooking: return "подача заявки на бронирование";
    case Permission::ViewOwnProjects: return "просмотр своих проектов";
    case Permission::ReportEquipmentState: return "изменение состояния оборудования";
    case Permission::UploadTracks: return "загрузка треков";
    case Permission::ListenOwnTracks: return "прослушивание доступных треков";
    case Permission::ListenAllTracks: return "прослушивание всех треков";
    case Permission::DeleteTracks: return "удаление треков";
    }
    return "неизвестная операция";
}

bool can(Role role, Permission perm) {
    switch (role) {
    case Role::ADMIN:
        return true;
    case Role::ENGINEER:
        switch (perm) {
        case Permission::ViewOwnSchedule:
        case Permission::ViewAllSchedule:
        case Permission::ManageProjects:
        case Permission::ReportEquipmentState:
        case Permission::UploadTracks:
        case Permission::ListenOwnTracks:
            return true;
        default:
            return false;
        }
    case Role::CLIENT:
        switch (perm) {
        case Permission::RequestBooking:
        case Permission::ViewOwnSchedule:
        case Permission::ViewOwnProjects:
        case Permission::ListenOwnTracks:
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