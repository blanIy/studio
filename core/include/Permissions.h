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
    DeleteTracks
};

std::string permissionLabel(Permission p);
bool can(Role role, Permission perm);
void require(Role role, Permission perm);