#include "Audit.h"

#include <ostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {
const AuditCategory kAll[] = {AuditCategory::ACCOUNT,  AuditCategory::PEOPLE,   AuditCategory::EQUIPMENT,
                              AuditCategory::CATALOG,  AuditCategory::ORDERS,   AuditCategory::PAYMENT,
                              AuditCategory::SESSIONS, AuditCategory::PROJECTS, AuditCategory::FAILURE,
                              AuditCategory::OTHER};
}

std::string toString(AuditCategory c) {
    switch (c) {
        case AuditCategory::ACCOUNT: return "ACCOUNT";
        case AuditCategory::PEOPLE: return "PEOPLE";
        case AuditCategory::EQUIPMENT: return "EQUIPMENT";
        case AuditCategory::CATALOG: return "CATALOG";
        case AuditCategory::ORDERS: return "ORDERS";
        case AuditCategory::PAYMENT: return "PAYMENT";
        case AuditCategory::SESSIONS: return "SESSIONS";
        case AuditCategory::PROJECTS: return "PROJECTS";
        case AuditCategory::FAILURE: return "FAILURE";
        case AuditCategory::OTHER: return "OTHER";
    }
    return "?";
}

std::string auditCategoryLabel(AuditCategory c) {
    switch (c) {
        case AuditCategory::ACCOUNT: return "Учётные записи и вход";
        case AuditCategory::PEOPLE: return "Клиенты и персонал";
        case AuditCategory::EQUIPMENT: return "Залы и оборудование";
        case AuditCategory::CATALOG: return "Каталог услуг";
        case AuditCategory::ORDERS: return "Заказы";
        case AuditCategory::PAYMENT: return "Оплата и счета";
        case AuditCategory::SESSIONS: return "Сессии и расписание";
        case AuditCategory::PROJECTS: return "Проекты и треки";
        case AuditCategory::FAILURE: return "Поломки оборудования";
        case AuditCategory::OTHER: return "Прочее";
    }
    return "?";
}

AuditCategory auditCategoryFromString(const std::string& s) {
    for (AuditCategory c : kAll)
        if (toString(c) == s) return c;
    throw ValidationException("неизвестная категория журнала: " + s);
}

AuditEntry::AuditEntry(int id, const DateTime& time, std::string actor, AuditCategory category, std::string text)
    : id_(id), time_(time), actor_(util::trim(actor)), category_(category), text_(util::trim(text)) {
    if (id_ < 0) throw ValidationException("id не может быть отрицательным");
    if (actor_.empty() || util::utf8Length(actor_) > kMaxActorLength) throw ValidationException("автор действия указан неверно");
    if (text_.empty()) throw ValidationException("текст записи журнала не может быть пустым");
    if (util::utf8Length(text_) > kMaxTextLength) {
        // длинные тексты обрезаем, а не отвергаем: журнал не должен мешать работе
        std::string cut;
        std::size_t chars = 0;
        for (std::size_t i = 0; i < text_.size() && chars < kMaxTextLength - 1; ++i) {
            if ((static_cast<unsigned char>(text_[i]) & 0xC0) != 0x80) ++chars;
            cut += text_[i];
        }
        while (!cut.empty() && (static_cast<unsigned char>(cut.back()) & 0xC0) == 0x80) cut.pop_back();
        if (!cut.empty() && static_cast<unsigned char>(cut.back()) >= 0xC0) cut.pop_back();
        text_ = cut + "…";
    }
}

void AuditEntry::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

std::string AuditEntry::toRecord() const {
    return "AUDIT|" + std::to_string(id_) + "|" + time_.toString() + "|" + util::escape(actor_) + "|" +
           toString(category_) + "|" + util::escape(text_);
}

AuditEntry AuditEntry::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 5) throw ValidationException("запись «AUDIT» должна содержать 5 полей");
    return AuditEntry(util::parseInt(f[0], "id"), DateTime::parse(f[1]), f[2], auditCategoryFromString(f[3]), f[4]);
}

std::ostream& operator<<(std::ostream& os, const AuditEntry& e) {
    return os << e.getTime() << " | " << e.getActor() << " | " << auditCategoryLabel(e.getCategory()) << " | " << e.getText();
}
