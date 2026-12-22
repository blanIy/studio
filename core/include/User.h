#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"

enum class Role { ADMIN, ENGINEER, CLIENT };

std::string toString(Role r);
std::string roleLabel(Role r);
Role roleFromString(const std::string& s);

struct LoginSecurityState { int failedAttempts = 0; long long lockedUntilMinutes = 0; };

class User {
public:
    static constexpr int kMaxFailedAttempts = 5;
    static constexpr long long kLockDurationMinutes = 5;

    User() = default;
    User(int id, const std::string& login, const std::string& salt, const std::string& passwordHash, Role role, int linkedPersonId = 0, LoginSecurityState security = {});

    int getId() const { return id_; }
    const std::string& getLogin() const { return login_; }
    const std::string& getSalt() const { return salt_; }
    const std::string& getPasswordHash() const { return passwordHash_; }
    Role getRole() const { return role_; }
    int getLinkedPersonId() const { return linkedPersonId_; }
    int getFailedAttempts() const { return failedAttempts_; }
    long long getLockedUntilMinutes() const { return lockedUntilMinutes_; }

    void setId(int id);
    void setCredentials(std::string salt, std::string passwordHash);

    bool isLocked(const DateTime& now) const;
    long long remainingLockMinutes(const DateTime& now) const;
    void registerFailure(const DateTime& now);
    void resetFailures();

    std::string toRecord() const;
    static User fromFields(const std::vector<std::string>& f);

    bool operator==(const User& o) const { return id_ == o.id_; }

private:
    int id_ = 0;
    std::string login_;
    std::string salt_;
    std::string passwordHash_;
    Role role_ = Role::CLIENT;
    int linkedPersonId_ = 0;
    int failedAttempts_ = 0;
    long long lockedUntilMinutes_ = 0;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const User& u) { return u.writeTo(os); }
};

