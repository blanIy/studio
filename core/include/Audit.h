#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"

// Журнал действий студии (вкладка администратора). Пароли и данные карт в журнал не попадают.
enum class AuditCategory { ACCOUNT, PEOPLE, EQUIPMENT, CATALOG, ORDERS, PAYMENT, SESSIONS, PROJECTS, FAILURE, OTHER };

std::string toString(AuditCategory c);
std::string auditCategoryLabel(AuditCategory c);
AuditCategory auditCategoryFromString(const std::string& s);

class AuditEntry {
public:
    static constexpr std::size_t kMaxTextLength = 500;
    static constexpr std::size_t kMaxActorLength = 100;

    AuditEntry() = default;
    AuditEntry(int id, const DateTime& time, const std::string& actor, AuditCategory category, const std::string& text);

    int getId() const { return id_; }
    const DateTime& getTime() const { return time_; }
    const std::string& getActor() const { return actor_; }
    AuditCategory getCategory() const { return category_; }
    const std::string& getText() const { return text_; }
    void setId(int id);

    std::string toRecord() const;
    static AuditEntry fromFields(const std::vector<std::string>& f);
    bool operator==(const AuditEntry& o) const { return id_ == o.id_; }

private:
    int id_ = 0;
    DateTime time_;
    std::string actor_;
    AuditCategory category_ = AuditCategory::OTHER;
    std::string text_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const AuditEntry& e) { return e.writeTo(os); }
};

