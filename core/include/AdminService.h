#pragma once
#include <string>

#include "AuthService.h"
#include "DateTime.h"
#include "Equipment.h"
#include "Person.h"
#include "Project.h"
#include "Skills.h"
#include "Studio.h"

// Данные звукорежиссёра, которые администратор вводит и меняет.
struct EngineerForm {
    std::string name;
    std::string phone;
    std::string email;
    SkillSet skills;
    double payRatePerHour = SoundEngineer::kDefaultPayRatePerHour;
    double perTrackPercent = SoundEngineer::kDefaultPerTrackPercent;
    int experienceYears = 0;
};

// Операции администратора над справочниками студии: каждая проверяет право и пишет журнал.
// Логику правил (ограничения, ссылки) ведёт Studio, интерфейсу остаётся только вызвать метод.
class AdminService {
public:
    AdminService(Studio& studio, AuthService& auth);

    // Клиенты (Permission::ManageClients)
    void updateClient(int clientId, const std::string& name, const std::string& phone, const std::string& email,
                      const std::string& bandName, double discountPercent);
    void removeClient(int clientId);

    // Звукорежиссёры и продюсеры (Permission::ManageStaff)
    int addEngineer(const EngineerForm& form);
    void updateEngineer(int engineerId, const EngineerForm& form);
    void removeEngineer(int engineerId);
    int addProducer(const std::string& name, const std::string& phone, const std::string& email,
                    const std::string& genreFocus, double hourlyRate);
    void updateProducer(int producerId, const std::string& name, const std::string& phone, const std::string& email,
                        const std::string& genreFocus, double hourlyRate);
    void removeProducer(int producerId);

    // Залы (Permission::ManageRooms)
    int addRoom(const std::string& name, double recordingRate, double rentalRate);
    void updateRoomRates(int roomId, double recordingRate, double rentalRate);
    void removeRoom(int roomId);

    // Оборудование (Permission::ManageEquipment)
    int addEquipment(const std::string& model, EquipmentType type, double rentalFee, bool critical);
    void removeEquipment(int equipmentId);
    void installEquipment(int roomId, int equipmentId);
    void uninstallEquipment(int roomId, int equipmentId);
    void repairEquipment(int equipmentId);

    // Проекты (Permission::ManageProjects; удаление только у администратора)
    int createProject(int clientId, const std::string& title, const std::string& genre);
    void advanceProject(int projectId, ProjectStatus next);
    void removeProject(int projectId);

    // Правка сеансов (Permission::PlanSessions): причина обязательна и видна клиенту
    void rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason, const DateTime& now);
    void reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now);
    void cancelSession(int sessionId, const std::string& reason, const DateTime& now);

    // Учётные записи (Permission::ManageUsers)
    void resetPassword(int userId, const std::string& newPassword);
    void removeUser(int userId);

private:
    Studio& studio_;
    AuthService& auth_;
};
