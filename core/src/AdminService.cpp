#include "AdminService.h"
#include <format>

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
    Client draft = studio_.queries().clients().get(clientId);
    draft.setName(name);
    draft.setPhone(phone);
    draft.setEmail(email);
    draft.setBandName(bandName);
    draft.setDiscountPercent(discountPercent);
    studio_.people().clientMutable(clientId) = draft;
    studio_.activity().audit(AuditCategory::PEOPLE, std::format("Изменены данные клиента #{}", std::to_string(clientId)));
}

void AdminService::removeClient(int clientId) {
    auth_.require(Permission::ManageClients);
    studio_.people().removeClient(clientId);
}

int AdminService::addEngineer(const EngineerForm& form) {
    auth_.require(Permission::ManageStaff);
    SoundEngineer e(0, form.name, form.phone, form.email, form.skills, EngineerRates{form.payRatePerHour, form.perTrackPercent}, form.experienceYears);
    return studio_.people().registerEngineer(std::move(e));
}

void AdminService::updateEngineer(int engineerId, const EngineerForm& form) {
    auth_.require(Permission::ManageStaff);
    SoundEngineer draft = studio_.queries().engineers().get(engineerId);
    fillEngineer(draft, form);
    studio_.people().engineerMutable(engineerId) = draft;
    studio_.activity().audit(AuditCategory::PEOPLE, std::format("Изменены данные звукорежиссёра #{} (ставка {}, за трек {}%)",
        std::to_string(engineerId), util::num(form.payRatePerHour), util::num(form.perTrackPercent)));
}

void AdminService::removeEngineer(int engineerId) {
    auth_.require(Permission::ManageStaff);
    studio_.people().removeEngineer(engineerId);
}

int AdminService::addProducer(const std::string& name, const std::string& phone, const std::string& email,
                              const std::string& genreFocus, double hourlyRate) {
    auth_.require(Permission::ManageStaff);
    return studio_.people().registerProducer(Producer(0, name, phone, email, genreFocus, hourlyRate));
}

void AdminService::updateProducer(int producerId, const std::string& name, const std::string& phone,
                                  const std::string& email, const std::string& genreFocus, double hourlyRate) {
    auth_.require(Permission::ManageStaff);
    Producer draft = studio_.queries().producers().get(producerId);
    draft.setName(name);
    draft.setPhone(phone);
    draft.setEmail(email);
    draft.setGenreFocus(genreFocus);
    draft.setHourlyRate(hourlyRate);
    studio_.people().producerMutable(producerId) = draft;
    studio_.activity().audit(AuditCategory::PEOPLE, std::format("Изменены данные продюсера #{}", std::to_string(producerId)));
}

void AdminService::removeProducer(int producerId) {
    auth_.require(Permission::ManageStaff);
    studio_.people().removeProducer(producerId);
}

int AdminService::addRoom(const std::string& name, double recordingRate, double rentalRate) {
    auth_.require(Permission::ManageRooms);
    return studio_.people().registerRoom(StudioRoom(0, name, recordingRate, rentalRate));
}

void AdminService::updateRoomRates(int roomId, double recordingRate, double rentalRate) {
    auth_.require(Permission::ManageRooms);
    StudioRoom draft = studio_.queries().rooms().get(roomId);
    draft.setRecordingRate(recordingRate);
    draft.setRentalRate(rentalRate);
    studio_.people().roomMutable(roomId) = draft;
    studio_.activity().audit(AuditCategory::EQUIPMENT, std::format("Изменены цены зала #{}: запись {}, аренда {}", std::to_string(roomId), util::num(recordingRate), util::num(rentalRate)));
}

void AdminService::removeRoom(int roomId) {
    auth_.require(Permission::ManageRooms);
    studio_.people().removeRoom(roomId);
}

int AdminService::addEquipment(const std::string& model, EquipmentType type, double rentalFee, bool critical) {
    auth_.require(Permission::ManageEquipment);
    return studio_.people().registerEquipment(Equipment(0, model, type, rentalFee, critical));
}

void AdminService::removeEquipment(int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.people().removeEquipment(equipmentId);
}

void AdminService::installEquipment(int roomId, int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.people().installEquipment(roomId, equipmentId);
}

void AdminService::uninstallEquipment(int roomId, int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.people().uninstallEquipment(roomId, equipmentId);
}

void AdminService::repairEquipment(int equipmentId) {
    auth_.require(Permission::ManageEquipment);
    studio_.people().repairEquipment(equipmentId);
}

int AdminService::createProject(int clientId, const std::string& title, const std::string& genre) {
    auth_.require(Permission::ManageProjects);
    return studio_.people().createProject(Project(0, clientId, title, genre));
}

void AdminService::advanceProject(int projectId, ProjectStatus next) {
    auth_.require(Permission::ManageProjects);
    studio_.people().advanceProject(projectId, next);
}

void AdminService::removeProject(int projectId) {
    auth_.require(Permission::DeleteTracks);  // удаление данных: только администратор
    studio_.people().removeProject(projectId);
}

void AdminService::rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason,
                                     const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.schedule().rescheduleSession(sessionId, newStart, reason, now);
}

void AdminService::reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.schedule().reassignSession(sessionId, newEngineerId, reason, now);
}

void AdminService::cancelSession(int sessionId, const std::string& reason, const DateTime& now) {
    auth_.require(Permission::PlanSessions);
    studio_.schedule().cancelSessionByAdmin(sessionId, reason, now);
}

void AdminService::resetPassword(int userId, const std::string& newPassword) {
    auth_.require(Permission::ManageUsers);
    User& user = studio_.queries().usersMutable().get(userId);
    if (auto violations = PasswordPolicy::validatePassword(user.getLogin(), newPassword, newPassword); !violations.empty()) throw WeakPasswordException(std::move(violations));
    const std::string salt = PasswordHasher::generateSalt();
    user.setCredentials(salt, PasswordHasher::hash(newPassword, salt));
    user.resetFailures();
    studio_.activity().audit(AuditCategory::ACCOUNT, std::format("Администратор сменил пароль учётной записи #{}", std::to_string(userId)));
}

void AdminService::removeUser(int userId) {
    using enum Role;
    auth_.require(Permission::ManageUsers);
    const User& user = studio_.queries().users().get(userId);
    if (const User* current = auth_.currentUser(); current != nullptr && current->getId() == userId)
        throw ConstraintViolationException("нельзя удалить учётную запись, под которой вы вошли");
    if (user.getRole() == ADMIN) {
        std::size_t admins = 0;
        for (const User& u : studio_.queries().users())
            if (u.getRole() == ADMIN) ++admins;
        if (admins <= 1) throw ConstraintViolationException("нельзя удалить последнего администратора");
    }
    if (user.getRole() == CLIENT)
        throw ConstraintViolationException("учётная запись клиента удаляется вместе с клиентом");
    const std::string login = user.getLogin();
    studio_.queries().usersMutable().remove(userId);
    studio_.activity().audit(AuditCategory::ACCOUNT, std::format("Удалена учётная запись #{} ({})", std::to_string(userId), login));
}
