#include "AuditService.h"

#include <algorithm>

#include "Permissions.h"
#include "Utils.h"

AuditService::AuditService(Studio& studio, AuthService& auth) : studio_(studio), auth_(auth) {}

std::vector<const AuditEntry*> AuditService::entries(const AuditFilter& f) const {
    auth_.require(Permission::ViewAuditLog);
    const std::string text = util::toLowerUtf8(f.textContains);
    const std::string actor = util::toLowerUtf8(f.actorContains);
    const long long from = f.from ? f.from->dayStart().toMinutes() : 0;
    const long long to = f.to ? f.to->dayStart().toMinutes() + 24 * 60 : 0;
    std::vector<const AuditEntry*> out;
    for (const auto& e : studio_.activity().auditLog()) {
        if (f.category && e.getCategory() != *f.category) continue;
        if (f.from && e.getTime().toMinutes() < from) continue;
        if (f.to && e.getTime().toMinutes() >= to) continue;
        if (!text.empty() && util::toLowerUtf8(e.getText()).find(text) == std::string::npos) continue;
        if (!actor.empty() && util::toLowerUtf8(e.getActor()).find(actor) == std::string::npos) continue;
        out.push_back(&e);
    }
    std::ranges::sort(out, [](const AuditEntry* a, const AuditEntry* b) {
        if (a->getTime() != b->getTime()) return a->getTime() > b->getTime();
        return a->getId() > b->getId();
    });
    if (f.limit != 0 && out.size() > f.limit) out.resize(f.limit);
    return out;
}

std::size_t AuditService::count() const {
    auth_.require(Permission::ViewAuditLog);
    return studio_.activity().auditLog().size();
}
