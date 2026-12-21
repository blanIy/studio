#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <sstream>

#include "DateTime.h"
#include "DemoData.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Person.h"
#include "Session.h"
#include "Skills.h"
#include "Storage.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "Utils.h"

namespace {

template <typename Ex, typename Fn>
void expectThrows(Fn&& fn) {
    bool caught = false;
    try {
        fn();
    }
    catch (const Ex&) {
        caught = true;
    }
    assert(caught);
}

bool near(double a, double b) {
    return std::fabs(a - b) < 0.005;
}

SessionData baseData(int clientId, int engineerId, int roomId, int projectId, const DateTime& start, double hours) {
    SessionData d;
    d.clientId = clientId;
    d.engineerId = engineerId;
    d.roomId = roomId;
    d.projectId = projectId;
    d.start = start;
    d.durationHours = hours;
    return d;
}

struct Fixture {
    Studio studio;
    int client = 0;
    int discounted = 0;
    int eng = 0;
    int eng2 = 0;
    int room = 0;
    int project = 0;
    int producer = 0;
    int mic = 0;

    Fixture() {
        client = studio.registerClient(Client(0, "Клиент", "+375291000001", "c@t.by", "Группа", 0.0));
        discounted = studio.registerClient(Client(0, "Скидочный", "+375291000002", "d@t.by", "Группа 2", 10.0));
        eng = studio.registerEngineer(SoundEngineer(0, "Инженер", "+375291000003", "e@t.by",
                                                    SkillSet{Skill::RECORDING}, 25.0, 4));
        eng2 = studio.registerEngineer(SoundEngineer(0, "Инженер 2", "+375291000004", "e2@t.by",
                                                     SkillSet{Skill::MIXING}, 30.0, 6));
        room = studio.registerRoom(StudioRoom(0, "Зал", 70.0, 60.0));
        producer = studio.registerProducer(Producer(0, "Продюсер", "+375291000005", "p@t.by", "рок", 20.0));
        mic = studio.registerEquipment(Equipment(0, "Микрофон", EquipmentType::MIC, 15.0, false));
        studio.installEquipment(room, mic);
        project = studio.createProject(Project(0, client, "Проект", "рок"));
        studio.advanceProject(project, ProjectStatus::RECORDING);
    }
};

void testSkillSet() {
    SkillSet s{Skill::RECORDING, Skill::BEATS};
    assert(s.has(Skill::RECORDING) && s.has(Skill::BEATS));
    assert(!s.has(Skill::MIXING) && !s.has(Skill::LYRICS));
    assert(s.bits() == 9U);
    assert(SkillSet::fromBits(9U) == s);
    assert(s.label() == "запись, биты");
    s.remove(Skill::RECORDING);
    assert(s.bits() == 8U);
    assert(SkillSet().empty() && SkillSet().label() == "нет");
    expectThrows<ValidationException>([] { SkillSet::fromBits(16U); });
}

void testEngineerValidationAndRecord() {
    expectThrows<ValidationException>([] {
        SoundEngineer(0, "И", "+375291000003", "e@t.by", SkillSet(), 25.0, 1);
    });
    expectThrows<ValidationException>([] {
        SoundEngineer(0, "И", "+375291000003", "e@t.by", SkillSet{Skill::BEATS}, 0.0, 1);
    });
    expectThrows<ValidationException>([] {
        SoundEngineer(0, "И", "+375291000003", "e@t.by", SkillSet{Skill::BEATS}, 25.0, 1, 100.5);
    });
    const SoundEngineer e(3, "Иван", "+375291000003", "e@t.by", SkillSet{Skill::MIXING, Skill::LYRICS}, 33.5, 7, 45.0);
    assert(near(e.getPerTrackPercent(), 45.0) && near(e.getPayRatePerHour(), 33.5) && near(e.hourlyCost(), 33.5));
    const auto rec = util::splitRecord(e.toRecord());
    const SoundEngineer back = SoundEngineer::fromFields(std::vector<std::string>(rec.begin() + 1, rec.end()));
    assert(back.getSkills() == e.getSkills() && near(back.getPerTrackPercent(), 45.0));
    assert(back.getName() == "Иван" && back.getExperienceYears() == 7);
    const SoundEngineer def(1, "Пётр", "+375291000003", "e@t.by", SkillSet{Skill::BEATS}, 25.0, 0);
    assert(near(def.getPerTrackPercent(), SoundEngineer::kDefaultPerTrackPercent));
}

void testRoomRates() {
    expectThrows<ValidationException>([] { StudioRoom(0, "З", 0.0, 10.0); });
    expectThrows<ValidationException>([] { StudioRoom(0, "З", 10.0, 0.0); });
    StudioRoom r(5, "Зал", 70.0, 60.0);
    const auto f = util::splitRecord(r.toRecord());
    assert(f.size() == 6);
    const StudioRoom back = StudioRoom::fromFields(std::vector<std::string>(f.begin() + 1, f.end()));
    assert(near(back.getRecordingRatePerHour(), 70.0) && near(back.getRentalRatePerHour(), 60.0));
}

void testNonFiniteSessionHours() {
    const DateTime start(2026, 12, 11, 14, 0);
    for (SessionType type : {SessionType::RECORDING, SessionType::MIXING, SessionType::MASTERING,
                             SessionType::REHEARSAL, SessionType::RENTAL}) {
        for (double hours : {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity()}) {
            const SessionData data = baseData(1, 1, 1, 1, start, hours);
            expectThrows<ValidationException>([type, &data] { makeSession(type, data, 1); });
        }
        for (double hours : {Session::kMinHours, Session::kMaxHours}) {
            const auto session = makeSession(type, baseData(1, 1, 1, 1, start, hours), 1);
            assert(session->durationHours() == hours);
            assert(session->end().toMinutes() - start.toMinutes() == std::llround(hours * 60.0));
        }
    }
    const auto valid = makeSession(SessionType::RENTAL, baseData(1, 0, 1, 0, start, 1.0), 1);
    auto fields = util::splitRecord(valid->toRecord());
    fields.erase(fields.begin());
    for (const char* hours : {"nan", "inf", "-inf"}) {
        fields[8] = hours;
        expectThrows<ValidationException>([&fields] { sessionFromFields(fields); });
    }
}

void testCostFormulas() {
    Fixture f;
    // Запись: (70 + 0) * 3 = 210; с продюсером (70 + 20) * 3 = 270; аренда микрофона +15
    assert(near(f.studio.estimateCost(SessionType::RECORDING, 4, 3.0, f.room, f.eng), 210.0));
    assert(near(f.studio.estimateCost(SessionType::RECORDING, 4, 3.0, f.room, f.eng, 0, f.producer), 270.0));
    assert(near(f.studio.estimateCost(SessionType::RECORDING, 4, 3.0, f.room, f.eng, 0, f.producer, {f.mic}), 285.0));
    // Скидка 10% применяется к итогу позиции, включая аренду оборудования
    assert(near(f.studio.estimateCost(SessionType::RECORDING, 4, 3.0, f.room, f.eng, f.discounted, f.producer, {f.mic}), 256.5));
    // Аренда зала: 60 * 2 = 120, без звукорежиссёра
    assert(near(f.studio.estimateCost(SessionType::RENTAL, 1, 2.0, f.room, 0), 120.0));
    assert(near(f.studio.estimateCost(SessionType::RENTAL, 1, 2.0, f.room, 0, f.discounted), 108.0));
    // Сведение: цена трека * число треков (цена по умолчанию 100, либо явная)
    assert(near(f.studio.estimateCost(SessionType::MIXING, 3, 6.0, f.room, f.eng2), 300.0));
    assert(near(f.studio.estimateCost(SessionType::MIXING, 3, 6.0, f.room, f.eng2, 0, 0, {}, 80.0), 240.0));
    assert(near(f.studio.estimateCost(SessionType::MASTERING, 2, 2.0, f.room, f.eng2, f.discounted, 0, {}, 50.0), 90.0));
    // Репетиция считается как запись
    assert(near(f.studio.estimateCost(SessionType::REHEARSAL, 3, 2.0, f.room, f.eng), 140.0));
    // Ограничения параметров
    expectThrows<ValidationException>([&f] { f.studio.estimateCost(SessionType::MIXING, 7, 6.0, f.room, f.eng2); });
    expectThrows<ValidationException>([&f] { f.studio.estimateCost(SessionType::RECORDING, 4, 3.0, f.room, 0); });
    expectThrows<NotFoundException>([&f] { f.studio.estimateCost(SessionType::RENTAL, 1, 2.0, f.room, 9999); });
}

void testRentalSessionWithoutEngineer() {
    Fixture f;
    const DateTime t(2026, 12, 20, 10, 0);
    // без проекта допустимо, инженера нет
    const int s1 = f.studio.planSession(SessionType::RENTAL, baseData(f.client, 0, f.room, 0, t, 2.0), 1);
    f.studio.confirmSession(s1);
    assert(near(f.studio.calculateSessionCost(s1), 120.0));
    // запись без проекта и без инженера по-прежнему недопустима
    expectThrows<ValidationException>([&f, &t] {
        f.studio.planSession(SessionType::RECORDING, baseData(f.client, 0, f.room, f.project, t, 2.0), 1);
    });
    expectThrows<ConstraintViolationException>([&f, &t] {
        f.studio.planSession(SessionType::RECORDING, baseData(f.client, f.eng, f.room, 0, t, 2.0), 1);
    });
    // зал занят -> конфликт; инженер 0 не считается «занятым» вторым участником
    const int s2 = f.studio.planSession(SessionType::RENTAL, baseData(f.discounted, 0, f.room, 0, t, 1.0), 1);
    expectThrows<ScheduleConflictException>([&f, &s2] { f.studio.confirmSession(s2); });
    const int room2 = f.studio.registerRoom(StudioRoom(0, "Зал 2", 50.0, 40.0));
    const int s3 = f.studio.planSession(SessionType::RENTAL, baseData(f.discounted, 0, room2, 0, t, 1.0), 1);
    f.studio.confirmSession(s3);
    assert(f.studio.engineerHours().empty());
    // свободный слот ищется и при engineerId = 0
    const auto slot = f.studio.findFreeSlot(f.room, 0, t, 2.0);
    assert(slot.has_value() && slot->toMinutes() != t.toMinutes());
    // запись в файл и обратно сохраняет engineerId = 0
    const std::string rec = f.studio.sessions().get(s1)->toRecord();
    const auto fields = util::splitRecord(rec);
    const auto restored = sessionFromFields(std::vector<std::string>(fields.begin() + 1, fields.end()));
    assert(restored->engineerId() == 0 && restored->type() == SessionType::RENTAL);
    assert(requiresProject(SessionType::RECORDING) && !requiresProject(SessionType::RENTAL) &&
           !requiresProject(SessionType::REHEARSAL));
}

void testRentalRequestAssignments() {
    Fixture f;
    RequestData d;
    d.clientId = f.client;
    d.type = SessionType::RENTAL;
    d.typeParam = 1;
    d.desiredStart = DateTime(2026, 12, 21, 12, 0);
    d.hours = 2.0;
    const DateTime now(2026, 12, 10, 9, 0);
    const int req = f.studio.submitRequest(d, now);
    const auto list = f.studio.availableAssignments(req);
    assert(!list.empty());
    for (const auto& a : list) assert(a.engineerId == 0);
    ApprovalData a;
    a.roomId = list.front().roomId;
    a.engineerId = 0;
    const int sid = f.studio.approveRequest(req, a, now);
    assert(f.studio.sessions().get(sid)->type() == SessionType::RENTAL);
}

void testPermissions() {
    assert(can(Role::CLIENT, Permission::PurchaseServices) && can(Role::CLIENT, Permission::ViewOwnOrders));
    assert(can(Role::CLIENT, Permission::UploadOrderFiles) && can(Role::CLIENT, Permission::ViewNotifications));
    assert(!can(Role::CLIENT, Permission::ManageCatalog) && !can(Role::CLIENT, Permission::ViewPayroll));
    assert(!can(Role::CLIENT, Permission::WorkOnOrders) && !can(Role::CLIENT, Permission::ViewOwnPayroll));
    assert(can(Role::ENGINEER, Permission::WorkOnOrders) && can(Role::ENGINEER, Permission::ViewOwnPayroll));
    assert(can(Role::ENGINEER, Permission::ViewNotifications));
    assert(!can(Role::ENGINEER, Permission::ManageOrders) && !can(Role::ENGINEER, Permission::PurchaseServices));
    assert(!can(Role::ENGINEER, Permission::ViewPayroll) && !can(Role::ENGINEER, Permission::ManageCatalog));
    for (auto p : {Permission::PurchaseServices, Permission::ManageCatalog, Permission::ManageOrders,
                   Permission::ViewPayroll, Permission::ViewNotifications, Permission::WorkOnOrders})
        assert(can(Role::ADMIN, p) && !permissionLabel(p).empty());
}

void testDemoDataAndStorage() {
    Studio st;
    seedDemoData(st);
    assert(st.rooms().size() == 2 && st.engineers().size() == 2);
    // запасное оборудование: не установлено ни в одном зале
    int spares = 0;
    for (const auto& e : st.equipment()) {
        bool installed = false;
        for (const auto& r : st.rooms()) installed = installed || r.hasEquipment(e.getId());
        if (!installed) ++spares;
    }
    assert(spares == 4);
    const std::string path = "pricing_core_test.db";
    Storage::save(st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.rooms().size() == 2 && loaded.engineers().size() == 2 && loaded.sessions().size() == 1);
    assert(loaded.engineers().get(1).getSkills() == st.engineers().get(1).getSkills());
    assert(near(loaded.rooms().get(1).getRentalRatePerHour(), 60.0));
    assert(near(loaded.calculateSessionCost(1), st.calculateSessionCost(1)));
    // Демо-сессия: (70 + 20) * 4 + аренда (15 + 10) = 385, скидка 10% -> 346.5
    assert(near(st.calculateSessionCost(1), 346.5));
    std::remove(path.c_str());

    // Файл прежней версии формата отвергается, студия не меняется
    {
        std::ostringstream out;
        out << "STUDIO_DB|1\n";
        const std::string old = "pricing_core_old.db";
        FILE* fp = std::fopen(old.c_str(), "w");
        assert(fp);
        std::fputs(out.str().c_str(), fp);
        std::fclose(fp);
        Studio untouched;
        seedDemoData(untouched);
        const std::size_t before = untouched.rooms().size();
        expectThrows<DataCorruptionException>([&untouched, &old] { Storage::load(untouched, old); });
        assert(untouched.rooms().size() == before);
        std::remove(old.c_str());
    }
}

}  // namespace

int main() {
    testSkillSet();
    testEngineerValidationAndRecord();
    testRoomRates();
    testNonFiniteSessionHours();
    testCostFormulas();
    testRentalSessionWithoutEngineer();
    testRentalRequestAssignments();
    testPermissions();
    testDemoDataAndStorage();
    std::cout << "OK\n";
    return 0;
}
