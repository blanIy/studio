#include <format>
#include <algorithm>
#include <cassert>
#include "TestAssertions.h"
#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "DateTime.h"
#include "Exceptions.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Skills.h"
#include "Storage.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "Utils.h"

namespace {

using testsupport::expectThrows;

const DateTime kDay(2026, 12, 21, 0, 0);
const DateTime kStamp(2026, 12, 10, 9, 0);

DateTime at(int hour, int minute = 0) {
    return DateTime(2026, 12, 21, hour, minute);
}

bool contains(const std::vector<DateTime>& v, const DateTime& d) {
    return std::ranges::find(v, d) != v.end();
}

struct World {
    Studio studio;
    int phoneCounter = 0;

    int addEngineer(const std::string& name, SkillSet skills) {
        ++phoneCounter;
        return studio.people().registerEngineer(SoundEngineer(0, name, std::format("+3752900000{}", std::to_string(10 + phoneCounter)), std::format("e{}@t.by", std::to_string(phoneCounter)), skills, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
    }

    int addRoom() {
        return studio.people().registerRoom(StudioRoom(0, std::format("Зал {}", std::to_string(studio.queries().rooms().size() + 1)), 70.0, 60.0));
    }

    int addClient() {
        ++phoneCounter;
        return studio.people().registerClient(Client(0, std::format("Клиент {}", phoneCounter), std::format("+3752900001{}", 10 + phoneCounter),
                                            std::format("c{}@t.by", std::to_string(phoneCounter)), "Группа", 0.0));
    }

    // Подтверждённая запись: отдельные зал и клиент, чтобы единственным ограничением был инженер.
    int book(int engineerId, const DateTime& start, double hours, int roomId = 0, int clientId = 0) {
        if (roomId == 0) roomId = addRoom();
        if (clientId == 0) clientId = addClient();
        const int project = studio.people().createProject(Project(0, clientId, "Проект", "рок"));
        studio.people().advanceProject(project, ProjectStatus::RECORDING);
        SessionData d;
        d.clientId = clientId;
        d.engineerId = engineerId;
        d.roomId = roomId;
        d.projectId = project;
        d.start = start;
        d.durationHours = hours;
        const int id = studio.schedule().planSession(SessionType::RECORDING, d, 2);
        studio.schedule().confirmSession(id);
        return id;
    }
};

void testCanTakeSession() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    const int mixOnly = w.addEngineer("И2", SkillSet{Skill::MIXING});
    const Studio& st = w.studio;

    // умение
    assert(st.schedule().engineerBlock(mixOnly, Skill::RECORDING, at(10), 1.0) == EngineerBlock::NO_SKILL);
    assert(st.schedule().canTakeSession(mixOnly, Skill::MIXING, at(10), 1.0));
    assert(st.schedule().canTakeSession(mixOnly, std::nullopt, at(10), 1.0));
    assert(st.schedule().canTakeSession(0, Skill::RECORDING, at(10), 1.0));  // без инженера
    expectThrows<NotFoundException>([&st] { st.schedule().canTakeSession(999, Skill::RECORDING, at(10), 1.0); });

    // занятость и перерыв 30 минут
    const int s1 = w.book(e1, at(10), 1.0);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(10, 30), 1.0) == EngineerBlock::BUSY);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(9), 1.5) == EngineerBlock::BUSY);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(11, 20), 1.0) == EngineerBlock::BREAK_TOO_SHORT);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(11), 1.0) == EngineerBlock::BREAK_TOO_SHORT);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(11, 30), 1.0) == EngineerBlock::NONE);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(8, 45), 1.0) == EngineerBlock::BREAK_TOO_SHORT);  // конец 09:45
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(8, 30), 1.0) == EngineerBlock::NONE);  // конец 09:30, перерыв ровно 30
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(8), 1.0) == EngineerBlock::NONE);
    // другой день не мешает
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, DateTime(2026, 12, 22, 10, 0), 1.0) == EngineerBlock::NONE);
    // собственная сессия не помеха при правке
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(10, 30), 1.0, s1) == EngineerBlock::NONE);
    assert(!engineerBlockLabel(EngineerBlock::BUSY).empty() && engineerBlockLabel(EngineerBlock::NONE).empty());
}

void testDayHoursLimit() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    w.book(e1, at(8), 4.0);
    w.book(e1, at(12, 30), 4.0);  // итого 8 часов
    const Studio& st = w.studio;
    const EngineerDayLoad load = st.schedule().engineerDayLoad(e1, kDay);
    assert(load.sessions == 2 && load.minutes == 480 && load.presenceMinutes() == 510);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, at(17), 0.5) == EngineerBlock::DAY_HOURS_LIMIT);
    assert(st.schedule().engineerBlock(e1, Skill::RECORDING, DateTime(2026, 12, 22, 17, 0), 0.5) == EngineerBlock::NONE);
    // 7.5 ч + 0.5 ч = ровно 8 ч допустимо
    World w2;
    const int x = w2.addEngineer("И", SkillSet{Skill::RECORDING});
    w2.book(x, at(8), 4.0);
    w2.book(x, at(12, 30), 3.5);
    assert(w2.studio.schedule().canTakeSession(x, Skill::RECORDING, at(16, 30), 0.5));
    assert(w2.studio.schedule().engineerBlock(x, Skill::RECORDING, at(16, 30), 1.0) == EngineerBlock::DAY_HOURS_LIMIT);
}

void testDaySessionsLimit() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    for (int h = 8; h <= 12; ++h) w.book(e1, at(h), 0.5);  // пять сессий по 30 минут с перерывом 30 минут
    assert(w.studio.schedule().engineerDayLoad(e1, kDay).sessions == 5);
    assert(w.studio.schedule().engineerBlock(e1, Skill::RECORDING, at(14), 0.5) == EngineerBlock::DAY_SESSIONS_LIMIT);
    assert(w.studio.schedule().canTakeSession(e1, Skill::RECORDING, DateTime(2026, 12, 22, 14, 0), 0.5));
    // планируемые и отменённые сессии не считаются
    World w2;
    const int x = w2.addEngineer("И", SkillSet{Skill::RECORDING});
    const int s = w2.book(x, at(8), 1.0);
    w2.studio.schedule().cancelSession(s);
    assert(w2.studio.schedule().engineerDayLoad(x, kDay).sessions == 0);
}

void testFreeSlots() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    const int e2 = w.addEngineer("И2", SkillSet{Skill::MIXING});
    const int room = w.addRoom();
    const int room2 = w.addRoom();

    auto empty = w.studio.schedule().freeSlots(room, e1, kDay, 1.0);
    assert(empty.size() == 31 && empty.front() == at(8) && empty.back() == at(23));
    assert(w.studio.schedule().freeSlots(room, 0, kDay, 12.0).size() == 9);  // 08:00 ... 12:00
    assert(w.studio.schedule().freeSlots(room, 0, kDay, 12.0).back() == at(12));
    expectThrows<ValidationException>([&w, &room, &e1] { w.studio.schedule().freeSlots(room, e1, kDay, 0.25); });
    expectThrows<ValidationException>([&w, &room, &e1] { w.studio.schedule().freeSlots(room, e1, kDay, 13.0); });
    expectThrows<NotFoundException>([&w, &e1] { w.studio.schedule().freeSlots(999, e1, kDay, 1.0); });
    expectThrows<NotFoundException>([&w, &room] { w.studio.schedule().freeSlots(room, 999, kDay, 1.0); });

    const int client = w.addClient();
    const int s1 = w.book(e1, at(10), 1.0, room, client);

    const auto noEngineer = w.studio.schedule().freeSlots(room, 0, kDay, 1.0);
    assert(!contains(noEngineer, at(9, 30)) && !contains(noEngineer, at(10)) && !contains(noEngineer, at(10, 30)));
    assert(contains(noEngineer, at(9)) && contains(noEngineer, at(11)));

    const auto withEngineer = w.studio.schedule().freeSlots(room, e1, kDay, 1.0);
    for (const DateTime& blocked : {at(9), at(9, 30), at(10), at(10, 30), at(11)}) assert(!contains(withEngineer, blocked));
    assert(contains(withEngineer, at(8)) && contains(withEngineer, at(11, 30)));

    // умение
    SlotOptions mixing;
    mixing.skill = Skill::MIXING;
    assert(w.studio.schedule().freeSlots(room, e1, kDay, 1.0, mixing).empty());
    assert(w.studio.schedule().freeSlots(room2, e2, kDay, 1.0, mixing).size() == 31);

    // клиент не может быть в двух сессиях сразу, даже в другом зале
    SlotOptions forClient;
    forClient.clientId = client;
    const auto otherRoom = w.studio.schedule().freeSlots(room2, e2, kDay, 1.0, forClient);
    assert(!contains(otherRoom, at(10)) && contains(otherRoom, at(11)));

    // правка существующей сессии: сама сессия не мешает
    SlotOptions editing;
    editing.ignoreSessionId = s1;
    assert(contains(w.studio.schedule().freeSlots(room, e1, kDay, 1.0, editing), at(10)));

    // «любой инженер»: подойдёт только тот, у кого есть умение и кто свободен
    SlotOptions rec;
    rec.skill = Skill::RECORDING;
    assert(!contains(w.studio.schedule().freeSlotsAnyEngineer(room2, kDay, 1.0, rec), at(10)));  // зал свободен, но e1 занят
    w.addEngineer("И3", SkillSet{Skill::RECORDING});
    assert(contains(w.studio.schedule().freeSlotsAnyEngineer(room2, kDay, 1.0, rec), at(10)));
    assert(!contains(w.studio.schedule().freeSlotsAnyEngineer(room, kDay, 1.0, rec), at(10)));  // зал занят
    // умения нет ни у кого
    SlotOptions lyrics;
    lyrics.skill = Skill::LYRICS;
    assert(w.studio.schedule().freeSlotsAnyEngineer(room2, kDay, 1.0, lyrics).empty());

    // findFreeSlot использует те же правила
    assert(w.studio.schedule().findFreeSlot(room, 0, kDay, 1.0) == std::optional<DateTime>(at(8)));
    World w3;
    const int x = w3.addEngineer("И", SkillSet{Skill::RECORDING});
    const int r = w3.addRoom();
    w3.book(x, at(8), 1.0, r);
    assert(w3.studio.schedule().findFreeSlot(r, 0, kDay, 1.0) == std::optional<DateTime>(at(9)));
    assert(w3.studio.schedule().findFreeSlot(r, x, kDay, 1.0) == std::optional<DateTime>(at(9, 30)));
}

void testPickEngineer() {
    using enum Skill;
    {  // пустой день: у всех максимальный штраф и нулевая загрузка -> меньший id
        World w;
        w.addEngineer("И1", SkillSet{RECORDING});
        w.addEngineer("И2", SkillSet{RECORDING});
        assert(w.studio.schedule().pickEngineer(RECORDING, at(12), 1.0) == std::optional<int>(1));
    }
    {  // уже в студии в этот день предпочтительнее инженера без сеансов
        World w;
        w.addEngineer("И1", SkillSet{RECORDING});
        const int e2 = w.addEngineer("И2", SkillSet{RECORDING});
        w.addEngineer("И3", SkillSet{RECORDING});
        w.book(e2, at(10), 1.0);
        assert(w.studio.schedule().pickEngineer(RECORDING, at(11, 30), 1.0) == std::optional<int>(e2));
    }
    {  // меньший прирост присутствия важнее меньшей загрузки
        World w;
        const int e1 = w.addEngineer("И1", SkillSet{RECORDING});
        const int e2 = w.addEngineer("И2", SkillSet{RECORDING});
        w.book(e1, at(10), 1.0);   // новая 12:00-13:00: прирост 1 ч
        w.book(e2, at(9), 1.0);
        w.book(e2, at(14), 1.0);   // новая внутри присутствия: прирост 0, загрузка 2 ч
        assert(w.studio.schedule().pickEngineer(RECORDING, at(12), 1.0) == std::optional<int>(e2));
    }
    {  // при равном приросте — меньшая загрузка, затем меньший id
        World w;
        const int e1 = w.addEngineer("И1", SkillSet{RECORDING});
        const int e2 = w.addEngineer("И2", SkillSet{RECORDING});
        w.book(e1, at(8), 1.0);
        w.book(e1, at(10), 1.0);
        w.book(e1, at(13, 30), 1.0);  // загрузка 3 ч, прирост 0
        w.book(e2, at(9), 1.0);
        w.book(e2, at(14), 1.0);      // загрузка 2 ч, прирост 0
        assert(w.studio.schedule().pickEngineer(RECORDING, at(12), 1.0) == std::optional<int>(e2));
        World w2;
        const int a = w2.addEngineer("И1", SkillSet{RECORDING});
        const int b = w2.addEngineer("И2", SkillSet{RECORDING});
        w2.book(a, at(9), 1.0);
        w2.book(a, at(14), 1.0);
        w2.book(b, at(9), 1.0);
        w2.book(b, at(14), 1.0);
        assert(w2.studio.schedule().pickEngineer(RECORDING, at(12), 1.0) == std::optional<int>(a));
    }
    {  // жёсткие ограничения: умение, занятость, лимиты
        World w;
        const int mix = w.addEngineer("Сведение", SkillSet{MIXING});
        const int e2 = w.addEngineer("И2", SkillSet{RECORDING});
        assert(w.studio.schedule().pickEngineer(RECORDING, at(12), 1.0) == std::optional<int>(e2));
        assert(w.studio.schedule().pickEngineer(MIXING, at(12), 1.0) == std::optional<int>(mix));
        assert(!w.studio.schedule().pickEngineer(LYRICS, at(12), 1.0).has_value());
        const int s = w.book(e2, at(12), 1.0);
        assert(!w.studio.schedule().pickEngineer(RECORDING, at(12, 30), 1.0).has_value());  // занят
        assert(!w.studio.schedule().pickEngineer(RECORDING, at(13, 20), 1.0).has_value());  // перерыв
        assert(w.studio.schedule().pickEngineer(RECORDING, at(12, 30), 1.0, s) == std::optional<int>(e2));
    }
}

void testAdminEdits() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    const int e2 = w.addEngineer("И2", SkillSet{Skill::RECORDING});
    const int mixOnly = w.addEngineer("И3", SkillSet{Skill::MIXING});
    const int room = w.addRoom();
    const int s1 = w.book(e1, at(10), 1.0, room);
    Studio& st = w.studio;

    // перенос
    expectThrows<ValidationException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(15), "  ", kStamp); });
    expectThrows<ConstraintViolationException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(7), "причина", kStamp); });
    expectThrows<ConstraintViolationException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(23, 30), "причина", kStamp); });
    assert(st.queries().sessions().get(s1)->start() == at(10) && st.queries().sessions().get(s1)->adminAction() == AdminAction::NONE);
    w.book(e2, at(15), 1.0, room);  // зал занят в 15:00
    expectThrows<ScheduleConflictException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(15), "причина", kStamp); });
    assert(st.queries().sessions().get(s1)->start() == at(10) && st.queries().sessions().get(s1)->adminAction() == AdminAction::NONE);
    st.schedule().rescheduleSession(s1, at(10, 30), "Сдвиг на полчаса", kStamp);  // пересечение с самой собой допустимо
    assert(st.queries().sessions().get(s1)->start() == at(10, 30));
    assert(st.queries().sessions().get(s1)->adminAction() == AdminAction::RESCHEDULED);
    assert(st.queries().sessions().get(s1)->adminNote() == "Сдвиг на полчаса");
    assert(adminActionLabel(AdminAction::RESCHEDULED) == "перенесена администратором");

    // перерыв инженера после переноса
    const int s3 = w.book(e1, at(13), 1.0);
    expectThrows<ConstraintViolationException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(11, 40), "причина", kStamp); });  // конец 12:40, до 13:00 только 20 минут
    (void)s3;

    // смена инженера
    expectThrows<ValidationException>([&st, &s1, &e2] { st.schedule().reassignSession(s1, e2, "", kStamp); });
    expectThrows<NotFoundException>([&st, &s1] { st.schedule().reassignSession(s1, 999, "причина", kStamp); });
    expectThrows<ConstraintViolationException>([&st, &s1, &mixOnly] { st.schedule().reassignSession(s1, mixOnly, "причина", kStamp); });
    w.book(e2, at(10, 30), 1.0);  // e2 занят одновременно с s1
    expectThrows<ScheduleConflictException>([&st, &s1, &e2] { st.schedule().reassignSession(s1, e2, "причина", kStamp); });
    assert(st.queries().sessions().get(s1)->engineerId() == e1 && st.queries().sessions().get(s1)->adminAction() == AdminAction::RESCHEDULED);
    const int e4 = w.addEngineer("И4", SkillSet{Skill::RECORDING});
    st.schedule().reassignSession(s1, e4, "Болезнь инженера", kStamp);
    assert(st.queries().sessions().get(s1)->engineerId() == e4 && st.queries().sessions().get(s1)->adminAction() == AdminAction::REASSIGNED);

    // аренда без инженера: заменить инженера нельзя, перенести можно
    SessionData rd;
    rd.clientId = w.addClient();
    rd.roomId = w.addRoom();
    rd.start = at(9);
    rd.durationHours = 2.0;
    const int rental = st.schedule().planSession(SessionType::RENTAL, rd, 1);
    st.schedule().confirmSession(rental);
    expectThrows<ConstraintViolationException>([&st, &rental, &e4] { st.schedule().reassignSession(rental, e4, "причина", kStamp); });
    st.schedule().rescheduleSession(rental, at(18), "Перенос по просьбе студии", kStamp);
    assert(st.queries().sessions().get(rental)->start() == at(18) && st.queries().sessions().get(rental)->engineerId() == 0);

    // запланированная (не подтверждённая) сессия переносится без проверок занятости
    SessionData pd;
    pd.clientId = w.addClient();
    pd.engineerId = e1;
    pd.roomId = room;
    pd.projectId = st.people().createProject(Project(0, pd.clientId, "П", "рок"));
    st.people().advanceProject(pd.projectId, ProjectStatus::RECORDING);
    pd.start = at(18);
    pd.durationHours = 1.0;
    const int planned = st.schedule().planSession(SessionType::RECORDING, pd, 2);
    st.schedule().rescheduleSession(planned, at(15), "Согласовано с клиентом", kStamp);
    assert(st.queries().sessions().get(planned)->start() == at(15) &&
           st.queries().sessions().get(planned)->status() == SessionStatus::PLANNED);
    expectThrows<ScheduleConflictException>([&st, &planned] { st.schedule().confirmSession(planned); });

    // отмена администратором
    expectThrows<ValidationException>([&st, &s1] { st.schedule().cancelSessionByAdmin(s1, " ", kStamp); });
    assert(st.queries().sessions().get(s1)->status() == SessionStatus::CONFIRMED);
    st.schedule().cancelSessionByAdmin(s1, "Зал закрыт на уборку", kStamp);
    assert(st.queries().sessions().get(s1)->status() == SessionStatus::CANCELLED);
    assert(st.queries().sessions().get(s1)->adminAction() == AdminAction::CANCELLED);
    assert(st.queries().sessions().get(s1)->adminNote() == "Зал закрыт на уборку");
    expectThrows<InvalidStatusTransitionException>([&st, &s1] { st.schedule().cancelSessionByAdmin(s1, "ещё раз", kStamp); });
    expectThrows<InvalidStatusTransitionException>([&st, &s1] { st.schedule().rescheduleSession(s1, at(16), "причина", kStamp); });
    expectThrows<InvalidStatusTransitionException>([&st, &s1, &e2] { st.schedule().reassignSession(s1, e2, "причина", kStamp); });
    // освободившееся время снова доступно
    assert(st.schedule().canTakeSession(e4, Skill::RECORDING, at(10, 30), 1.0));

    // слишком длинная причина
    expectThrows<ValidationException>([&st, &rental] { st.schedule().rescheduleSession(rental, at(19), std::string(301, 'a'), kStamp); });
    assert(st.queries().sessions().get(rental)->start() == at(18));
}

void testAdminFieldsPersistence() {
    World w;
    const int e1 = w.addEngineer("И1", SkillSet{Skill::RECORDING});
    const int s1 = w.book(e1, at(10), 1.0);
    w.studio.schedule().rescheduleSession(s1, at(12), "Зал №2 | ремонт\nвторая строка", kStamp);
    const std::string rec = w.studio.queries().sessions().get(s1)->toRecord();
    const auto fields = util::splitRecord(rec);
    assert(fields.size() == 15);
    const auto back = sessionFromFields(std::vector<std::string>(fields.begin() + 1, fields.end()));
    assert(back->adminAction() == AdminAction::RESCHEDULED);
    assert(back->adminNote() == "Зал №2 | ремонт\nвторая строка");
    assert(back->start() == at(12));

    const std::string path = "scheduling_test.db";
    Storage::save(w.studio, path);
    Studio loaded;
    Storage::load(loaded, path);
    std::remove(path.c_str());
    assert(loaded.queries().sessions().get(s1)->adminNote() == "Зал №2 | ремонт\nвторая строка");

    // несогласованные поля отвергаются
    std::vector<std::string> bad(fields.begin() + 1, fields.end());
    bad[11] = "NONE";
    bad[12] = "причина без действия";
    expectThrows<ValidationException>([&bad] { sessionFromFields(bad); });
}

}  // namespace

int main() {
    testCanTakeSession();
    testDayHoursLimit();
    testDaySessionsLimit();
    testFreeSlots();
    testPickEngineer();
    testAdminEdits();
    testAdminFieldsPersistence();
    std::cout << "OK\n";
    return 0;
}
