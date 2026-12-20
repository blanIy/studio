#include "AdminService.h"

#include "Exceptions.h"
#include "PasswordHasher.h"
#include "PasswordPolicy.h"
#include "Permissions.h"
#include "Utils.h"

namespace {

void fillEngineer(SoundEngineer& e, const EngineerForm& f) {
    e.setName(f.name);
    e.setPhone(f.phone);
    e.setEmail(f.email);
    e.setSkills(f.skills);
    e.setPayRatePerHour(f.payRatePerHour);
    e.setPerTrackPercent(f.perTrackPercent);
    e.setExperienceYears(f.experienceYears);
}

}  // namespace

AdminService::AdminService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

void AdminService::updateClient(int clientId, const std::string& name, const std::string& phone,
                                const std::string& email, const std::string& bandName, double discountPercent) {
    auth_.require(Permission::ManageClients);
    // Проверяем на копии: при ошибке данные клиента не меняются.
    Client draft = studio_.clients().get(clientId);
    draft.setName(name);
    draft.setPhone(phone);
    draft.setEmail(email);
    draft.setBandName(bandName);
    draft.setDiscountPercent(discountPercent);
    studio_.clientMutable(clientId) = draft;
    studio_.audit(AuditCategory::PEOPLE, "Изменены данные клиента #" + std::to_string(clientId));
}

void AdminService::removeClient(int clientId) {
    auth_.require(Permission::ManageClients);
    studio_.removeClient(clientId);
}

int AdminService::addEngineer(const EngineerForm& form) {
    auth_.require(Permission::ManageStaff);
    SoundEngineer e(0, form.name, form.phone, form.email, form.skills, form.payRatePerHour, form.experienceYears,
                    form.perTrackPercent);
    return studio_.registerEngineer(std::move(e));
}

void AdminService::updateEngineer(int engineerId, const EngineerForm& form) {
    auth_.require(Permission::ManageStaff);
    SoundEngineer draft = studio_.engineers().get(engineerId);
    fillEngineer(draft, form);
    studio_.engineerMutable(engineerId) = draft;
    studio_.audit(AuditCategory::PEOPLE, "Изменены данные звукорежиссёра #" + std::to_string(engineerId) +
                                             " (ставка " + util::num(form.payRatePerHour) + ", за трек " +
                                             util::num(form.perTrackPercent) + "%)");
}

void AdminService::removeEngineer(int engineerId) {
    auth_.require(Permission::ManageStaff);
    studio_.removeEngineer(engineerId);
}

int AdminService::addProducer(const std::string& name, const std::string& phone, const std::string& email,
                              const std::string& genreFocus, double hourlyRate) {
    auth_.require(Permission::ManageStaff);
    return studio_.registerProducer(Producer(0, name, phone, email, genreFocus, hourlyRate));
}

void AdminService::updateProducer(int producerId, const std::string& name, const std::string& phone,
                                  const std::string& email, const std::string& genreFocus, double hourlyRate) {
    auth_.require(Permission::ManageStaff);
    Producer draft = studio_.producers().get(producerId);
    draft.setName(name);
    draft.setPhone(phone);
    draft.setEmail(email);
    draft.setGenreFocus(genreFocus);
    draft.setHourlyRate(hourlyRate);
    studio_.producerMutable(producerId) = draft;
    studio_.audit(AuditCategory::PEOPLE, "Изменены данные продюсера #" + std::to_string(producerId));
}

void AdminService::removeProducer(int producerId) {
    auth_.require(Permission::ManageStaff);
    studio_.removeProducer(producerId);
}

int AdminService::addRoom(const std::string& name, double recordingRate, double rentalRate) {
    auth_.require(Permission::ManageRooms);
    return studio_.registerRoom(StudioRoom(0, name, recordingRate, rentalRate));
}

void AdminService::updateRoomRates(int roomId, double recordingRate, double rentalRate) {
    auth_.require(Permission::ManageRooms);
    StudioRoom draft = studio_.rooms().get(roomId);
    draft.setRecordingRate(recordingRate);
    draft.setRentalRate(rentalRate);
    studio_.roomMutable(roomId) = draft;
    studio_.audit(AuditCategory::EQUIPMENT, "Изменены цены зала #" + std::to_string(roomId) + ": запись " +
                                                util::num(recordingRate) + ", аренда " + util::num(rentalRate));
}

void AdminService::removeRoom(int roomId) {
    auth_.require(Permission::ManageRooms);
    studio_.removeRoom(roomId);
}

int AdminService::addEquipment(const std::string& model, EquipmentType type, double rentalFee, bool critical) {
    auth_.require(Permission::ManageEquipment);
    return studio_.registerEquipment(Equipment(0, model, type, rentalFee, critical));
}

void AdminService::removeEquipment(int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.removeEquipment(equipmentId);
}

void AdminService::installEquipment(int roomId, int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.installEquipment(roomId, equipmentId);
}

void AdminService::uninstallEquipment(int roomId, int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.uninstallEquipment(roomId, equipmentId);
}

void AdminService::repairEquipment(int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.repairEquipment(equipmentId);
}

int AdminService::createProject(int clientId, const std::string& title, const std::string& genre) {
    auth_.require(Permission::ManageProjects);
    return studio_.createProject(Project(0, clientId, title, genre));
}

void AdminService::advanceProject(int projectId, ProjectStatus next) {
    auth_.require(Permission::ManageProjects);
    studio_.advanceProject(projectId, next);
}

void AdminService::removeProject(int projectId) {
    auth_.require(Permission::DeleteTracks);  // удаление данных: только администратор
    studio_.removeProject(projectId);
}

void AdminService::rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason,
                                     const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.rescheduleSession(sessionId, newStart, reason, now);
}

void AdminService::reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.reassignSession(sessionId, newEngineerId, reason, now);
}

void AdminService::cancelSession(int sessionId, const std::string& reason, const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.cancelSessionByAdmin(sessionId, reason, now);
}

void AdminService::resetPassword(int userId, const std::string& newPassword) {
    auth_.require(Permission::ManageUsers);
    User& user = studio_.usersMutable().get(userId);
    auto violations = PasswordPolicy::validatePassword(user.getLogin(), newPassword, newPassword);
    if (!violations.empty()) throw WeakPasswordException(std::move(violations));
    const std::string salt = PasswordHasher::generateSalt();
    user.setCredentials(salt, PasswordHasher::hash(newPassword, salt));
    user.resetFailures();
    studio_.audit(AuditCategory::ACCOUNT, "Администратор сменил пароль учётной записи #" + std::to_string(userId));
}

void AdminService::removeUser(int userId) {
    auth_.require(Permission::ManageUsers);
    const User& user = studio_.users().get(userId);
    const User* current = auth_.currentUser();
    if (current != nullptr && current->getId() == userId)
        throw ConstraintViolationException("нельзя удалить учётную запись, под которой вы вошли");
    if (user.getRole() == Role::ADMIN) {
        std::size_t admins = 0;
        for (const User& u : studio_.users())
            if (u.getRole() == Role::ADMIN) ++admins;
        if (admins <= 1) throw ConstraintViolationException("нельзя удалить последнего администратора");
    }
    if (user.getRole() == Role::CLIENT)
        throw ConstraintViolationException("учётная запись клиента удаляется вместе с клиентом");
    const std::string login = user.getLogin();
    studio_.usersMutable().remove(userId);
    studio_.audit(AuditCategory::ACCOUNT, "Удалена учётная запись #" + std::to_string(userId) + " (" + login + ")");
}
