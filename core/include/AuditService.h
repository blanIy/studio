#pragma once
#include <optional>
#include <string>
#include <vector>

#include "AuthService.h"
#include "Audit.h"
#include "Studio.h"

struct AuditFilter {
    std::optional<AuditCategory> category;
    std::optional<DateTime> from;  // с начала этого дня
    std::optional<DateTime> to;    // по конец этого дня включительно
    std::string textContains;      // без учёта регистра
    std::string actorContains;     // без учёта регистра
    std::size_t limit = 0;         // 0 = без ограничения
};

// Вкладка «Журнал действий» администратора (Permission::ViewAuditLog).
class AuditService {
public:
    AuditService(Studio& studio, AuthService& auth);

    std::vector<const AuditEntry*> entries(const AuditFilter& filter = {}) const;  // новые первыми
    std::size_t count() const;

private:
    Studio& studio_;
    AuthService& auth_;
};
