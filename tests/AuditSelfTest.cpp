#include <algorithm>
#include <string_view>
#include <format>
#include <cassert>
#include "TestAssertions.h"
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "AuditService.h"
#include "AuthService.h"
#include "CheckoutService.h"
#include "DateTime.h"
#include "DemoData.h"
#include "EquipmentFailureService.h"
#include "Exceptions.h"
#include "MockPaymentGateway.h"
#include "ServiceCatalog.h"
#include "Storage.h"
#include "Studio.h"
#include "Utils.h"

namespace fs = std::filesystem;

namespace {

using testsupport::expectThrows;

const DateTime kNow(2026, 12, 10, 9, 0);
const std::string kTmp = "audit_test_tmp";

DateTime at(int day, int hour, int minute = 0) {
    return DateTime(2026, 12, day, hour, minute);
}

bool containsText(const std::vector<const AuditEntry*>& v, std::string_view needle) {
    return std::ranges::any_of(v, [needle](const AuditEntry* e) {
        return e->getText().find(needle) != std::string::npos;
    });
}

struct Env {
    Studio st;
    AuthService auth;
    CheckoutService checkout;
    AuditService audit;
    ServiceCatalog catalog;
    EquipmentFailureService failures;

    Env() : auth(st), checkout(st, auth, kTmp + "/media"), audit(st, auth), catalog(st, auth), failures(st, auth) {
        fs::remove_all(kTmp);
        fs::create_directories(kTmp);
        seedDemoData(st);
        auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
                                   Client(0, "Артист", "+375293333333", "a1@s.by", "Band", 0));
        auth.login("admin", "Studio@2026", kNow);
        auth.createStaffAccount("volkov_eng", "Sound#Pass2026", Role::ENGINEER, 1);
        auth.logout();
    }
};

void testAccessAndLoginEntries() {
    Env e;
    expectThrows<PermissionDeniedException>([&e] { e.audit.entries(); });
    e.auth.login("artist1", "Client1@2026", kNow);
    expectThrows<PermissionDeniedException>([&e] { e.audit.entries(); });
    expectThrows<PermissionDeniedException>([&e] { e.audit.count(); });
    e.auth.logout();
    e.auth.login("volkov_eng", "Sound#Pass2026", kNow);
    expectThrows<PermissionDeniedException>([&e] { e.audit.entries(); });
    e.auth.logout();

    // неудачные попытки входа: пароль и введённые данные карты в журнал не попадают
    expectThrows<AuthenticationException>([&e] { e.auth.login("admin", "WrongSecret#99", kNow); });
    expectThrows<AuthenticationException>([&e] { e.auth.login("nobody", "WrongSecret#99", kNow); });
    e.auth.login("admin", "Studio@2026", kNow);
    const auto all = e.audit.entries();
    assert(all.size() == e.audit.count() && !all.empty());
    assert(!containsText(all, "WrongSecret") && !containsText(all, "Studio@2026") && !containsText(all, "Client1@2026"));
    AuditFilter failed;
    failed.actorContains = "гость";
    const auto guests = e.audit.entries(failed);
    assert(guests.size() == 2 && containsText(guests, "Неудачная попытка входа"));
    AuditFilter logins;
    logins.category = AuditCategory::ACCOUNT;
    logins.textContains = "вход в систему";
    const auto entries = e.audit.entries(logins);
    assert(!entries.empty());
    bool adminActor = false;
    for (const AuditEntry* x : entries)
        if (x->getActor().rfind("admin (", 0) == 0) adminActor = true;
    assert(adminActor);
    // новые первыми
    for (std::size_t i = 1; i < all.size(); ++i)
        assert(all[i - 1]->getTime() > all[i]->getTime() ||
               (all[i - 1]->getTime() == all[i]->getTime() && all[i - 1]->getId() > all[i]->getId()));
    // выход фиксируется
    e.auth.logout();
    e.auth.login("admin", "Studio@2026", kNow);
    assert(containsText(e.audit.entries(), "Выход из системы"));
}

void testActionsAreRecorded() {
    Env e;
    e.auth.login("artist1", "Client1@2026", kNow);
    NewOrderItem n;
    n.serviceId = 1;
    n.params.roomId = 1;
    n.params.hours = 2.0;
    n.slotStart = at(21, 12);
    n.details[DetailKey::kTrackTitle] = "Трек";
    const int itemId = e.checkout.addItem(n, kNow);
    MockPaymentGateway gateway;
    PaymentDetails card{"4929 3141 5926 5358", "IVAN PETROV", "12/30", "123"};
    e.checkout.checkout({itemId}, gateway, card, kNow);
    e.auth.logout();

    e.auth.login("admin", "Studio@2026", kNow);
    Tariff t = e.st.catalog().services().get(3)->tariff(1);
    t.price = 110.0;
    e.catalog.updateTariff(3, t);
    e.st.schedule().rescheduleSession(e.st.queries().orderItems().get(itemId).data().sessionId, at(21, 15), "Сдвиг", kNow);
    int crit = 0;
    for (int eqId : e.st.queries().rooms().get(1).equipmentIds())
        if (e.st.queries().equipment().get(eqId).isCritical()) crit = eqId;
    e.failures.reportBroken(crit, kNow);

    AuditFilter f;
    f.category = AuditCategory::ORDERS;
    assert(containsText(e.audit.entries(f), "добавил в «Мои покупки»"));
    f.category = AuditCategory::PAYMENT;
    assert(containsText(e.audit.entries(f), "Оплачен заказ #"));
    f.category = AuditCategory::CATALOG;
    assert(containsText(e.audit.entries(f), "изменён тариф"));
    f.category = AuditCategory::SESSIONS;
    assert(containsText(e.audit.entries(f), "перенесена"));
    f.category = AuditCategory::FAILURE;
    assert(containsText(e.audit.entries(f), "Поломка оборудования"));
    f.category = AuditCategory::EQUIPMENT;
    assert(containsText(e.audit.entries(f), "отправлено в ремонт"));
    f.category = AuditCategory::PEOPLE;
    assert(!e.audit.entries(f).empty());  // демо-данные: регистрация клиентов и персонала
    // данные карты в журнале отсутствуют
    const auto all = e.audit.entries();
    assert(!containsText(all, "4929") && !containsText(all, "IVAN PETROV"));
    // кто выполнил действие
    AuditFilter byActor;
    byActor.actorContains = "ARTIST1";  // без учёта регистра
    byActor.category = AuditCategory::PAYMENT;
    assert(!e.audit.entries(byActor).empty());
}

void testFiltersAndLimit() {
    Env e;
    e.st.activity().setClock([] { return DateTime(2026, 12, 12, 10, 0); });
    e.st.activity().audit(AuditCategory::OTHER, "Альфа-проба");
    e.st.activity().setClock([] { return DateTime(2026, 12, 14, 18, 30); });
    e.st.activity().audit(AuditCategory::OTHER, "Бета-проба");
    e.st.activity().setClock([] { return DateTime(2026, 12, 20, 9, 0); });
    e.st.activity().audit(AuditCategory::OTHER, "Гамма-проба");
    e.auth.login("admin", "Studio@2026", kNow);

    AuditFilter f;
    f.textContains = "ПРОБА";
    const auto text = e.audit.entries(f);
    assert(text.size() == 3 && text[0]->getText() == "Гамма-проба" && text[2]->getText() == "Альфа-проба");
    f.from = at(14, 0);
    f.to = at(14, 0);  // день включительно
    const auto oneDay = e.audit.entries(f);
    assert(oneDay.size() == 1 && oneDay[0]->getText() == "Бета-проба" && oneDay[0]->getTime() == at(14, 18, 30));
    f.from = at(13, 0);
    f.to = at(31, 0);
    assert(e.audit.entries(f).size() == 2);
    f.limit = 1;
    assert(e.audit.entries(f).size() == 1 && e.audit.entries(f)[0]->getText() == "Гамма-проба");
    AuditFilter none;
    none.textContains = "нет такого текста";
    assert(e.audit.entries(none).empty());
    // пустой текст не допускается, слишком длинный обрезается
    expectThrows<ValidationException>([&e] { e.st.activity().audit(AuditCategory::OTHER, "   "); });
    e.st.activity().audit(AuditCategory::OTHER, std::string(700, 'z'));
    AuditFilter longOnes;
    longOnes.textContains = "zzzz";
    const auto cut = e.audit.entries(longOnes);
    assert(cut.size() == 1 && util::utf8Length(cut[0]->getText()) == AuditEntry::kMaxTextLength);
    e.st.activity().setClock(nullptr);
}

void testCapacityAndPersistence() {
    Env e;
    e.st.activity().setClock([] { return DateTime(2026, 12, 12, 10, 0); });
    for (std::size_t i = 0; i < Studio::kMaxAuditEntries + 100; ++i) e.st.activity().audit(AuditCategory::OTHER, std::format("Запись {}", std::to_string(i)));
    assert(e.st.activity().auditLog().size() == Studio::kMaxAuditEntries);
    // самые старые записи вытеснены, новые остались
    bool hasNewest = false;
    bool hasOldest = false;
    for (const auto& x : e.st.activity().auditLog()) {
        if (x.getText() == std::format("Запись {}", std::to_string(Studio::kMaxAuditEntries + 99))) hasNewest = true;
        if (x.getText() == "Запись 0") hasOldest = true;
    }
    assert(hasNewest && !hasOldest);
    e.st.activity().setClock(nullptr);

    const std::string path = kTmp + "/audit.db";
    Storage::save(e.st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.activity().auditLog().size() == e.st.activity().auditLog().size());
    assert(loaded.activity().auditLog().begin()->toRecord() == e.st.activity().auditLog().begin()->toRecord());
    const std::string path2 = kTmp + "/audit2.db";
    Storage::save(loaded, path2);
    std::ifstream a(path);
    std::ifstream b(path2);
    std::stringstream sa;
    std::stringstream sb;
    sa << a.rdbuf();
    sb << b.rdbuf();
    assert(sa.str() == sb.str());
    // новая запись после загрузки получает свободный id
    loaded.activity().audit(AuditCategory::OTHER, "После загрузки");
    int maxId = 0;
    for (const auto& x : loaded.activity().auditLog()) maxId = std::max(maxId, x.getId());
    assert(loaded.activity().auditLog().size() <= Studio::kMaxAuditEntries && maxId > 0);

    // повреждения
    std::string text = sa.str();
    const auto pos = text.find("|OTHER|");
    assert(pos != std::string::npos);
    text.replace(pos, 7, "|WRONG|");
    std::ofstream out(kTmp + "/bad.db", std::ios::trunc);
    out << text;
    out.close();
    Studio untouched;
    expectThrows<DataCorruptionException>([&untouched] { Storage::load(untouched, kTmp + "/bad.db"); });
    assert(untouched.activity().auditLog().empty());
}

}  // namespace

int main() {
    testAccessAndLoginEntries();
    testActionsAreRecorded();
    testFiltersAndLimit();
    testCapacityAndPersistence();
    fs::remove_all(kTmp);
    std::cout << "OK\n";
    return 0;
}
