#include <array>
#include <cassert>
#include "TestAssertions.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include "AuditService.h"
#include "AuthService.h"
#include "CheckoutService.h"
#include "DateTime.h"
#include "DemoData.h"
#include "EquipmentFailureService.h"
#include "Exceptions.h"
#include "MockPaymentGateway.h"
#include "OrderService.h"
#include "ReportService.h"
#include "ServiceCatalog.h"
#include "Studio.h"
#include "Utils.h"

namespace fs = std::filesystem;

namespace {

using testsupport::expectThrows;

using testsupport::near;

const DateTime kNow(2026, 12, 10, 9, 0);
const std::string kTmp = "reports_test_tmp";

DateTime at(int day, int hour, int minute = 0) {
    return DateTime(2026, 12, day, hour, minute);
}

struct Env {
    Studio st;
    AuthService auth;
    CheckoutService checkout;
    OrderService orders;
    ReportService reports;
    AuditService audit;
    ServiceCatalog catalog;
    int clientId = 0;
    std::array<int, 7> items = {{0}};  // 1..6 — позиции сценария

    Env() : auth(st), checkout(st, auth, kTmp + "/media"), orders(st, auth), reports(st, auth), audit(st, auth), catalog(st, auth) {
        fs::remove_all(kTmp);
        fs::create_directories(kTmp);
        seedDemoData(st);
        auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        const int cu = auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
                                                  Client(0, "Артист", "+375293333333", "a1@s.by", "Band", 0));
        clientId = st.queries().users().get(cu).getLinkedPersonId();
        auth.login("admin", "Studio@2026", kNow);
        auth.createStaffAccount("volkov_eng", "Sound#Pass2026", Role::ENGINEER, 1);
        auth.createStaffAccount("kim_eng", "Studio#Pass2026", Role::ENGINEER, 2);
        auth.logout();
    }

    void as(const std::string& login, const std::string& pw) {
        auth.logout();
        auth.login(login, pw, kNow);
    }
    void asAdmin() { as("admin", "Studio@2026"); }
    void asClient() { as("artist1", "Client1@2026"); }
    void asVolkov() { as("volkov_eng", "Sound#Pass2026"); }
    void asKim() { as("kim_eng", "Studio#Pass2026"); }

    OrderFile audioFile(const std::string& name) const {
        std::ofstream out(kTmp + "/" + name, std::ios::binary);
        out << "xxxx";
        OrderFile f;
        f.role = FileRole::kAudio;
        f.path = kTmp + "/" + name;
        return f;
    }

    // Шесть позиций одним заказом (10 декабря): запись, сведение в студии, сведение онлайн, текст, дистрибуция, подарок
    void buildScenario() {
        asClient();
        NewOrderItem n;
        n.serviceId = 1;  // запись 2 ч в зале A: 140
        n.params.roomId = 1;
        n.params.hours = 2.0;
        n.slotStart = at(15, 12);
        n.details[DetailKey::kTrackTitle] = "Трек 1";
        items[1] = checkout.addItem(n, kNow);

        n = NewOrderItem();
        n.serviceId = 3;  // сведение в студии, 2 трека по 100: 200
        n.params.tariffId = 1;
        n.params.tracksCount = 2;
        n.params.roomId = 1;
        n.slotStart = at(16, 10);
        n.details[DetailKey::kTrackTitle] = "Трек 2";
        items[2] = checkout.addItem(n, kNow);

        n = NewOrderItem();
        n.serviceId = 3;  // сведение онлайн, 1 трек: 100
        n.params.tariffId = 1;
        n.params.tracksCount = 1;
        n.params.online = true;
        n.details[DetailKey::kTrackTitle] = "Трек 3";
        n.files.push_back(audioFile("t3.wav"));
        items[3] = checkout.addItem(n, kNow);

        n = NewOrderItem();
        n.serviceId = 4;  // текст, тариф 2: 250
        n.params.tariffId = 2;
        n.details[DetailKey::kGenre] = "поп";
        items[4] = checkout.addItem(n, kNow);

        n = NewOrderItem();
        n.serviceId = 7;  // дистрибуция, сингл: 80
        n.params.tariffId = 1;
        n.details[DetailKey::kReleaseTitle] = "Релиз";
        n.details[DetailKey::kArtist] = "Артист";
        n.files.push_back(audioFile("t5.mp3"));
        items[5] = checkout.addItem(n, kNow);

        n = NewOrderItem();
        n.serviceId = 6;  // «Песня в подарок»: 200, слот 2 ч в зале B
        n.params.tariffId = 1;
        n.slotStart = at(18, 14);
        n.details[DetailKey::kTrackTitle] = "Подарок";
        n.files.push_back(audioFile("t6.wav"));
        items[6] = checkout.addItem(n, kNow);

        MockPaymentGateway g;
        PaymentDetails card{"1", "H", "01/30", "1"};
        checkout.checkout({}, g, card, kNow);

        // часть стоимости сведения онлайн условно возвращена
        st.orderOps().orderItemMutable(items[3]).addRefund(50.0);

        asAdmin();
        orders.assignExecutor(items[3], 2);
        orders.assignExecutor(items[4], 1);
        asKim();
        orders.startWork(items[3]);
        orders.finishWork(items[3], at(17, 10));
        asVolkov();
        orders.startWork(items[4]);
        orders.finishWork(items[4], at(17, 11));
        asAdmin();
        orders.adminFinish(items[5], at(17, 12));
    }
};

void checkReportPermissions(Env& e, const DateTime& from, const DateTime& to, const DateTime& asOf) {
    // ---- права
    e.asClient();
    expectThrows<PermissionDeniedException>([&e, &from, &to] { e.reports.revenue(from, to); });
    expectThrows<PermissionDeniedException>([&e, &from, &to, &asOf] { e.reports.payrollSheet(from, to, asOf); });
    expectThrows<PermissionDeniedException>([&e, &from, &to] { e.reports.efficiency(from, to); });
    expectThrows<PermissionDeniedException>([&e, &from, &to, &asOf] { e.reports.myPayroll(from, to, asOf); });
    e.asKim();
    expectThrows<PermissionDeniedException>([&e, &from, &to] { e.reports.revenue(from, to); });
    expectThrows<PermissionDeniedException>([&e, &from, &to, &asOf] { e.reports.payrollSheet(from, to, asOf); });
    expectThrows<PermissionDeniedException>([&e, &from, &to, &asOf] { e.reports.payroll(1, from, to, asOf); });
    expectThrows<PermissionDeniedException>([&e, &from, &to, &asOf] { e.reports.studioResult(from, to, asOf); });


}

void checkRevenue(Env& e, const DateTime& from, const DateTime& to) {
    // ---- выручка
    e.asAdmin();
    const RevenueReport rev = e.reports.revenue(from, to);
    assert(rev.orders == 1 && rev.items == 6);
    assert(near(rev.gross, 970.0) && near(rev.refunds, 50.0) && near(rev.net, 920.0) && near(rev.averageCheck, 920.0));
    assert(rev.byDay.size() == 22 && rev.byDay[0].day == at(10, 0));
    assert(near(rev.byDay[0].net, 920.0) && rev.byDay[0].orders == 1 && near(rev.byDay[1].net, 0.0));
    double sum = 0.0;
    for (const DayRevenue& d : rev.byDay) sum += d.net;
    assert(near(sum, rev.net));
    assert(rev.byService.size() == 6 - 0 || rev.byService.size() == 5);
    for (std::size_t i = 1; i < rev.byService.size(); ++i) assert(rev.byService[i - 1].net() >= rev.byService[i].net());
    double byServiceNet = 0.0;
    for (const RevenueLine& l : rev.byService) byServiceNet += l.net();
    assert(near(byServiceNet, rev.net));
    bool foundMixing = false;
    for (const RevenueLine& l : rev.byService)
        if (l.name == "Сведение и мастеринг") {
            foundMixing = true;
            assert(l.items == 2 && near(l.gross, 300.0) && near(l.refunds, 50.0));
        }
    assert(foundMixing);
    // период без заказов
    const RevenueReport empty = e.reports.revenue(at(1, 0), at(9, 0));
    assert(empty.orders == 0 && near(empty.net, 0.0) && near(empty.averageCheck, 0.0) && empty.byDay.size() == 9);
    expectThrows<ValidationException>([&e] { e.reports.revenue(at(10, 0), at(9, 0)); });
    expectThrows<ValidationException>([&e] { e.reports.revenue(DateTime(2026, 1, 1, 0, 0), DateTime(2027, 12, 31, 0, 0)); });


}

void checkPayroll(Env& e, const DateTime& from, const DateTime& to, const DateTime& asOf) {
    // ---- оплата труда: Волков (25/ч, 40%) и Ким (35/ч, 40%)
    const PayrollReport volkov = e.reports.payroll(1, from, to, asOf);
    assert(near(volkov.hours, 4.0) && near(volkov.hourlyTotal, 100.0) && near(volkov.perTrackTotal, 100.0) && near(volkov.total, 200.0));
    assert(volkov.lines.size() == 3);
    for (std::size_t i = 1; i < volkov.lines.size(); ++i) assert(volkov.lines[i - 1].date <= volkov.lines[i].date);
    const PayrollReport kim = e.reports.payroll(2, from, to, asOf);
    assert(near(kim.hours, 0.0) && near(kim.hourlyTotal, 0.0));
    assert(near(kim.perTrackTotal, 100.0) && near(kim.total, 100.0) && kim.lines.size() == 2);  // 40% от 200 и от 100 - 50
    bool mixingInStudio = false;
    for (const PayrollLine& l : kim.lines)
        if (l.kind == PayrollLine::Kind::PER_TRACK && l.sessionId != 0) {
            mixingInStudio = true;
            assert(near(l.base, 200.0) && near(l.amount, 80.0) && near(l.percent, 40.0));
        }
    assert(mixingInStudio);  // сведение в студии оплачивается процентом, а не по часам
    const PayrollSheet sheet = e.reports.payrollSheet(from, to, asOf);
    assert(sheet.reports.size() == 2 && near(sheet.total, 300.0));
    // сессии, которые ещё не прошли, не начисляются
    const PayrollReport early = e.reports.payroll(1, from, to, at(15, 13));
    assert(near(early.hours, 0.0) && near(early.total, 100.0));  // только текст: сессия 15 декабря заканчивается в 14:00
    const PayrollReport afterRec = e.reports.payroll(1, from, to, at(15, 14));
    assert(near(afterRec.hours, 2.0) && near(afterRec.total, 150.0));
    // период ограничивает начисления по дате окончания сессии и дате выполнения
    const PayrollReport shortPeriod = e.reports.payroll(2, at(16, 0), at(16, 0), asOf);
    assert(near(shortPeriod.total, 80.0) && shortPeriod.lines.size() == 1);

    // ---- итог студии
    const StudioResult res = e.reports.studioResult(from, to, asOf);
    assert(near(res.revenue, 920.0) && near(res.payroll, 300.0) && near(res.result, 620.0));

    // ---- звукорежиссёр видит только своё
    e.asKim();
    const PayrollReport mine = e.reports.myPayroll(from, to, asOf);
    assert(mine.engineerId == 2 && near(mine.total, 100.0));
    assert(near(e.reports.payroll(2, from, to, asOf).total, 100.0));
}

void testRevenueAndPayroll() {
    Env e;
    e.buildScenario();
    const DateTime from = at(10, 0);
    const DateTime to = at(31, 0);
    const DateTime asOf = at(20, 0);
    // сессии подобраны по умениям
    assert(e.st.queries().sessions().get(e.st.queries().orderItems().get(e.items[1]).data().sessionId)->engineerId() == 1);
    assert(e.st.queries().sessions().get(e.st.queries().orderItems().get(e.items[2]).data().sessionId)->engineerId() == 2);
    assert(e.st.queries().sessions().get(e.st.queries().orderItems().get(e.items[6]).data().sessionId)->engineerId() == 1);

    checkReportPermissions(e, from, to, asOf);
    checkRevenue(e, from, to);
    checkPayroll(e, from, to, asOf);
}

void testEfficiency() {
    Studio st;
    AuthService auth(st);
    ReportService reports(st, auth);
    auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
    auth.login("admin", "Studio@2026", kNow);
    const int a = st.people().registerEngineer(SoundEngineer(0, "Инженер А", "+375291000001", "a@s.by", SkillSet{Skill::RECORDING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
    const int b = st.people().registerEngineer(SoundEngineer(0, "Инженер Б", "+375291000002", "b@s.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 5));
    const int r1 = st.people().registerRoom(StudioRoom(0, "Зал 1", 70.0, 60.0));
    const int r2 = st.people().registerRoom(StudioRoom(0, "Зал 2", 50.0, 40.0));
    const int c1 = st.people().registerClient(Client(0, "Клиент 1", "+375293000001", "c1@s.by", "G1", 0));
    const int c2 = st.people().registerClient(Client(0, "Клиент 2", "+375293000002", "c2@s.by", "G2", 0));
    const int c3 = st.people().registerClient(Client(0, "Клиент 3", "+375293000003", "c3@s.by", "G3", 0));
    auto project = [&st](int client) {
        const int p = st.people().createProject(Project(0, client, "П", "рок"));
        st.people().advanceProject(p, ProjectStatus::RECORDING);
        return p;
    };
    auto book = [&project, &st](SessionType type, int client, int eng, int room, const DateTime& start, double hours) {
        SessionData d;
        d.clientId = client;
        d.engineerId = eng;
        d.roomId = room;
        d.projectId = requiresProject(type) ? project(client) : 0;
        d.start = start;
        d.durationHours = hours;
        const int id = st.schedule().planSession(type, d, 1);
        st.schedule().confirmSession(id);
        return id;
    };
    book(SessionType::MIXING, c1, b, r1, at(20, 10), 1.0);      // сессия 1: только Б умеет сводить
    book(SessionType::RECORDING, c2, a, r2, at(20, 11, 30), 1.0);  // сессия 2: фактически у А
    book(SessionType::RENTAL, c3, 0, r1, at(20, 15), 2.0);      // аренда без инженера не учитывается
    const int cancelled = book(SessionType::RECORDING, c3, a, r2, at(20, 18), 1.0);
    st.schedule().cancelSession(cancelled);
    book(SessionType::RECORDING, c3, a, r2, at(25, 10), 1.0);   // вне периода

    const EfficiencyReport rep = reports.efficiency(at(20, 0), at(20, 0));
    assert(rep.sessionsConsidered == 2);
    // как назначено: два инженера по часу
    assert(rep.actual.engineerDays == 2 && rep.actual.engineersUsed == 2 && rep.actual.presenceMinutes == 120);
    assert(rep.actual.idleMinutes == 0 && rep.actual.loadMinutes == 120);
    // первый свободный по номеру: сессия 2 уходит к А, как и фактически
    assert(rep.naive.engineerDays == 2 && rep.naive.presenceMinutes == 120 && rep.naive.idleMinutes == 0);
    // умный подбор: сессия 2 уходит к Б, который уже в студии (перерыв ровно 30 минут)
    assert(rep.smart.engineerDays == 1 && rep.smart.engineersUsed == 1 && rep.smart.sessions == 2);
    assert(rep.smart.presenceMinutes == 150 && rep.smart.idleMinutes == 30 && rep.smart.loadMinutes == 120);
    assert(rep.smart.unassigned == 0 && rep.naive.unassigned == 0);
    assert(rep.engineerDaysSaved == 1 && rep.presenceSavedMinutes == -30 && rep.idleSavedMinutes == -30);
    assert(rep.actualDays.size() == static_cast<std::size_t>(rep.actual.engineerDays));
    long long work = 0;
    long long presence = 0;
    int count = 0;
    for (const EngineerDayReport& day : rep.actualDays) {
        assert(day.day == at(20, 0));
        assert(day.engineerId == a || day.engineerId == b);
        work += day.loadMinutes;
        presence += day.presenceMinutes;
        count += day.sessions;
    }
    assert(work == rep.actual.loadMinutes && presence == rep.actual.presenceMinutes);
    assert(count == rep.sessionsConsidered);
    // широкий период видит и дальнюю сессию
    const EfficiencyReport wide = reports.efficiency(at(20, 0), at(26, 0));
    assert(wide.sessionsConsidered == 3);
    // без права доступа
    auth.logout();
    expectThrows<PermissionDeniedException>([&reports] { reports.efficiency(at(20, 0), at(20, 0)); });
    // пустой период
    auth.login("admin", "Studio@2026", kNow);
    const EfficiencyReport none = reports.efficiency(at(1, 0), at(2, 0));
    assert(none.sessionsConsidered == 0 && none.smart.engineerDays == 0 && near(none.presenceSavedPercent, 0.0));
}

void testFailureLogReport() {
    Env e;
    e.asClient();
    NewOrderItem n;
    n.serviceId = 1;
    n.params.roomId = 1;
    n.params.hours = 2.0;
    n.slotStart = at(21, 12);
    n.details[DetailKey::kTrackTitle] = "Трек";
    const int id = e.checkout.addItem(n, kNow);
    MockPaymentGateway g;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({id}, g, card, kNow);
    EquipmentFailureService failures(e.st, e.auth);
    int stock = 0;
    int crit = 0;
    for (int eqId : e.st.queries().rooms().get(1).equipmentIds())
        if (e.st.queries().equipment().get(eqId).isCritical()) crit = eqId;
    for (const auto& x : e.st.queries().equipment())
        if (e.st.schedule().roomOfEquipment(x.getId()) == 0 && x.getType() == e.st.queries().equipment().get(crit).getType()) stock = x.getId();
    assert(crit != 0 && stock != 0);
    e.asAdmin();
    failures.reportBroken(crit, at(12, 10));
    const auto log = e.reports.failureLog(at(12, 0), at(12, 0));
    assert(log.size() >= 2);
    for (const AuditEntry* x : log) assert(x->getCategory() == AuditCategory::FAILURE && x->getTime() == at(12, 10));
    assert(e.reports.failureLog(at(1, 0), at(11, 0)).empty());
    // звукорежиссёр может сообщить о поломке, но журнал поломок ему недоступен
    e.asVolkov();
    expectThrows<PermissionDeniedException>([&e] { e.reports.failureLog(at(12, 0), at(12, 0)); });
}

}  // namespace

int main() {
    testRevenueAndPayroll();
    testEfficiency();
    testFailureLogReport();
    fs::remove_all(kTmp);
    std::cout << "OK\n";
    return 0;
}
