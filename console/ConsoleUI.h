#pragma once
#include <optional>
#include <string>
#include <vector>

#include "AuthService.h"
#include "Studio.h"

class ConsoleUI {
public:
    explicit ConsoleUI(Studio& studio, std::string dataFile = "studio_data.txt", std::string logFile = "studio.log",
        std::string reportFile = "report.txt");
    void run();

private:
    int choose(const std::string& title, const std::vector<std::string>& items, const std::string& zeroLabel = "Назад") const;
    DateTime currentDateTime() const;
    std::optional<int> chooseCode(const std::string& title, const std::vector<std::string>& items,
                                  const std::vector<int>& codes) const;

    bool authScreen();
    void bootstrapScreen();
    void registerClientScreen();
    void loginScreen();
    void mainMenu();

    void usersMenu();
    void accountMenu();
    void clientsMenu();
    void staffMenu();
    void roomsMenu();
    void projectsMenu();
    void sessionsMenu();
    void invoicesMenu();
    void reportsMenu() const;
    void fileMenu();

    void handleUserChoice(int c);
    void handleClientChoice(int c);
    void handleStaffChoice(int c);
    void handleRoomChoice(int code);
    void handleProjectChoice(int code, const User* user, Role role);
    void handleSessionChoice(int code, const User* user, Role role);
    void handleReportChoice(int c) const;

    void createSession();
    void printStatistics() const;

    Studio& studio_;
    AuthService auth_;
    std::string dataFile_;
    std::string logFile_;
    std::string reportFile_;
};