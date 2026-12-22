#include "Audit.h"

#include <cstddef>
#include <format>
#include <array>
#include <ostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {
const std::array<AuditCategory, 10> kAll = {{AuditCategory::ACCOUNT,  AuditCategory::PEOPLE,   AuditCategory::EQUIPMENT,
                              AuditCategory::CATALOG,  AuditCategory::ORDERS,   AuditCategory::PAYMENT,
                              AuditCategory::SESSIONS, AuditCategory::PROJECTS, AuditCategory::FAILURE,
                              AuditCategory::OTHER}};
}

std::string toString(AuditCategory c) {
    switch (c) {
        using enum AuditCategory;
        case ACCOUNT: return "ACCOUNT";
        case PEOPLE: return "PEOPLE";
        case EQUIPMENT: return "EQUIPMENT";
        case CATALOG: return "CATALOG";
        case ORDERS: return "ORDERS";
        case PAYMENT: return "PAYMENT";
        case SESSIONS: return "SESSIONS";
        case PROJECTS: return "PROJECTS";
        case FAILURE: return "FAILURE";
        case OTHER: return "OTHER";
    }
    return "?";
}

std::string auditCategoryLabel(AuditCategory c) {
    switch (c) {
        using enum AuditCategory;
        case ACCOUNT: return "Учётные записи и вход";
        case PEOPLE: return "Клиенты и персонал";
        case EQUIPMENT: return "Залы и оборудование";
        case CATALOG: return "Каталог услуг";
        case ORDERS: return "Заказы";
        case PAYMENT: return "Оплата и счета";
        case SESSIONS: return "Сессии и расписание";
        case PROJECTS: return "Проекты и треки";
        case FAILURE: return "Поломки оборудования";
        case OTHER: return "Прочее";
    }
    return "?";
}

AuditCategory auditCategoryFromString(const std::string& s) {
    for (AuditCategory c : kAll)
        if (toString(c) == s) return c;
    throw ValidationException("неизвестная категория журнала: " + s);
}

AuditEntry::AuditEntry(int id, const DateTime& time, const std::string& actor, AuditCategory category, const std::string& text)
    : id_(id), time_(time), actor_(util::trim(actor)), category_(category), text_(util::trim(text)) {
    if (id_ < 0) throw ValidationException("id не может быть отрицательным");
    if (actor_.empty() || util::utf8Length(actor_) > kMaxActorLength) throw ValidationException("автор действия указан неверно");
    if (text_.empty()) throw ValidationException("текст записи журнала не может быть пустым");
    if (util::utf8Length(text_) > kMaxTextLength) {
        // длинные тексты обрезаем, а не отвергаем: журнал не должен мешать работе
        std::string cut;
        std::size_t chars = 0;
        for (std::size_t i = 0; i < text_.size() && chars < kMaxTextLength - 1; ++i) {
            if ((static_cast<std::byte>(text_[i]) & std::byte{0xC0}) != std::byte{0x80}) ++chars;
            cut += text_[i];
        }
        while (!cut.empty() && (static_cast<std::byte>(cut.back()) & std::byte{0xC0}) == std::byte{0x80}) cut.pop_back();
        if (!cut.empty() && static_cast<std::byte>(cut.back()) >= std::byte{0xC0}) cut.pop_back();
        text_ = cut + "…";
    }
}

void AuditEntry::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

std::string AuditEntry::toRecord() const {
    return util::buildRecord(
        "AUDIT|",
        id_,
        "|",
        time_.toString(),
        "|",
        util::escape(actor_),
        "|",
        toString(category_),
        "|",
        util::escape(text_));
}

AuditEntry AuditEntry::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 5) throw ValidationException("запись «AUDIT» должна содержать 5 полей");
    return AuditEntry(util::parseInt(f[0], "id"), DateTime::parse(f[1]), f[2], auditCategoryFromString(f[3]), f[4]);
}

std::ostream& AuditEntry::writeTo(std::ostream& os) const {
    const auto& e = *this;
    return os << e.getTime() << " | " << e.getActor() << " | " << auditCategoryLabel(e.getCategory()) << " | " << e.getText();
}
