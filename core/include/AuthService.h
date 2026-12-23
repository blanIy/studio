#pragma once
#include <string>

#include "DateTime.h"
#include "Permissions.h"
#include "Person.h"
#include "Studio.h"
#include "User.h"

class AuthService {
public:
    explicit AuthService(Studio& studio);

    bool needsBootstrap() const;
    int bootstrapAdmin(const std::string& login, const std::string& password, const std::string& confirm);

    int registerClientAccount(const std::string& login,
        const std::string& password,
        const std::string& confirm,
        Client clientData);

    int createStaffAccount(const std::string& login,
        const std::string& password,
        Role role,
        int linkedPersonId);

    const User& login(const std::string& login, const std::string& password, const DateTime& now);
    void logout();
    // Текущий пользователь хранится по id: указатель на элемент вектора мог бы
    // «повиснуть» при добавлении новых учётных записей или загрузке из файла.
    const User* currentUser() const { return currentUserId_ == 0 ? nullptr : studio_.queries().users().find(currentUserId_); }

    void require(Permission perm) const;
    void changePassword(const std::string& oldPassword,
        const std::string& newPassword,
        const std::string& confirm);

private:
    Studio& studio_;
    int currentUserId_ = 0;
};