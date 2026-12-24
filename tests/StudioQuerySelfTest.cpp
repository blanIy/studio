#include <type_traits>
#include <cassert>
#include <iostream>
#include <vector>

#include "DateTime.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "StudioRoom.h"

namespace {

    SessionData makeBaseSessionData(int clientId, int engineerId, int roomId, int projectId,
        const DateTime& start, double durationHours) {
        SessionData d;
        d.clientId = clientId;
        d.engineerId = engineerId;
        d.roomId = roomId;
        d.projectId = projectId;
        d.start = start;
        d.durationHours = durationHours;
        return d;
    }

    void testInvoicesUnpaid() {
        Studio studio;
        const int c1 = studio.people().registerClient(Client(0, "Клиент 1", "+375291000001", "c1@test.by", "B1", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "Инженер 1", "+375291000002", "e1@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.people().createProject(Project(0, c1, "Проект 1", "рок"));

        assert(studio.queries().statistics().invoicesUnpaid == 0);

        const int s1 = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 10, 10, 0), 1.0), 4);
        const int s2 = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 10, 12, 0), 1.0), 4);
        studio.schedule().confirmSession(s1);
        studio.schedule().confirmSession(s2);

        const int inv1 = studio.schedule().issueInvoice(s1);
        studio.schedule().issueInvoice(s2);
        assert(studio.queries().statistics().invoicesUnpaid == 2);

        studio.schedule().payInvoice(inv1, DateTime(2026, 12, 10, 13, 0));
        assert(studio.queries().statistics().invoicesUnpaid == 1);
    }

    void testProjectsOfClientAndEngineer() {
        Studio studio;
        const int c1 = studio.people().registerClient(Client(0, "Клиент А", "+375292000001", "ca@test.by", "GA", 0.0));
        const int c2 = studio.people().registerClient(Client(0, "Клиент Б", "+375292000002", "cb@test.by", "GB", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "Инженер А", "+375292000003", "ea@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 4));
        const int e2 = studio.people().registerEngineer(SoundEngineer(0, "Инженер Б", "+375292000004", "eb@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 4));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал А", 50.0, 40.0));

        const int p1 = studio.people().createProject(Project(0, c1, "П1", "рок"));
        const int p2 = studio.people().createProject(Project(0, c1, "П2", "джаз"));
        const int p3 = studio.people().createProject(Project(0, c2, "П3", "поп"));

        const auto c1Projects = studio.queries().projectsOfClient(c1);
        assert(c1Projects.size() == 2);
        assert(c1Projects[0]->getId() == p1);
        assert(c1Projects[1]->getId() == p2);

        const auto c2Projects = studio.queries().projectsOfClient(c2);
        assert(c2Projects.size() == 1);
        assert(c2Projects[0]->getId() == p3);

        assert(studio.queries().projectsOfClient(9999).empty());
        assert(studio.queries().projectsOfEngineer(e1).empty());
        assert(studio.queries().projectsOfEngineer(9999).empty());

        const int sForP1 = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 11, 10, 0), 1.0), 3);
        const int sForP2 = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p2, DateTime(2026, 12, 11, 12, 0), 1.0), 3);
        studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c2, e2, r1, p3, DateTime(2026, 12, 11, 14, 0), 1.0), 3);

        auto eng1Projects = studio.queries().projectsOfEngineer(e1);
        assert(eng1Projects.size() == 2);
        assert(eng1Projects[0]->getId() == p1);
        assert(eng1Projects[1]->getId() == p2);

        studio.schedule().cancelSession(sForP2);
        eng1Projects = studio.queries().projectsOfEngineer(e1);
        assert(eng1Projects.size() == 1);
        assert(eng1Projects[0]->getId() == p1);

        studio.schedule().cancelSession(sForP1);
        assert(studio.queries().projectsOfEngineer(e1).empty());
    }

    void testUpcomingSessions() {
        Studio studio;
        const int c1 = studio.people().registerClient(Client(0, "К1", "+375293000001", "k1@test.by", "BK1", 0.0));
        const int c2 = studio.people().registerClient(Client(0, "К2", "+375293000002", "k2@test.by", "BK2", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "И1", "+375293000003", "i1@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int e2 = studio.people().registerEngineer(SoundEngineer(0, "И2", "+375293000004", "i2@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.people().createProject(Project(0, c1, "Альбом", "рок"));
        const int p2 = studio.people().createProject(Project(0, c2, "Сингл", "поп"));

        const DateTime now(2026, 12, 12, 12, 0);

        const int pastId = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 9, 0), 1.0), 2);
        const int laterId = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 16, 0), 1.0), 2);
        const int soonId = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 13, 0), 1.0), 2);
        const int cancelledId = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 14, 30), 1.0), 2);
        const int otherClientId = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c2, e2, r1, p2, DateTime(2026, 12, 12, 15, 0), 1.0), 2);

        (void)pastId;
        (void)otherClientId;
        studio.schedule().cancelSession(cancelledId);

        const auto allForC1 = studio.queries().upcomingSessionsOfClient(c1, now, 0);
        assert(allForC1.size() == 2);
        assert(allForC1[0]->getId() == soonId);
        assert(allForC1[1]->getId() == laterId);

        const auto limitedForC1 = studio.queries().upcomingSessionsOfClient(c1, now, 1);
        assert(limitedForC1.size() == 1);
        assert(limitedForC1[0]->getId() == soonId);

        const auto allForE1 = studio.queries().upcomingSessionsOfEngineer(e1, now, 0);
        assert(allForE1.size() == 2);
        assert(allForE1[0]->getId() == soonId);
        assert(allForE1[1]->getId() == laterId);

        const auto limitedForE1 = studio.queries().upcomingSessionsOfEngineer(e1, now, 2);
        assert(limitedForE1.size() == 2);
        assert(studio.queries().upcomingSessionsOfClient(c2, now, 0).size() == 1);
    }

    void testSessionsBetween() {
        Studio studio;
        const int c1 = studio.people().registerClient(Client(0, "К1", "+375294000001", "k1b@test.by", "B1", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "И1", "+375294000002", "i1b@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.people().createProject(Project(0, c1, "Проект", "рок"));

        const int sMorningB = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 10, 0), 2.0), 4);
        const int sMorningA = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 10, 0), 1.0), 2);
        const int sCancelled = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 13, 0), 1.0), 2);
        const int sAfternoon = studio.schedule().planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 15, 0), 2.0), 3);

        studio.schedule().cancelSession(sCancelled);

        assert(studio.queries().sessionsBetween(DateTime(2026, 12, 14, 12, 0), DateTime(2026, 12, 14, 12, 0)).empty());
        assert(studio.queries().sessionsBetween(DateTime(2026, 12, 14, 16, 0), DateTime(2026, 12, 14, 12, 0)).empty());

        const auto overlapWindow = studio.queries().sessionsBetween(DateTime(2026, 12, 14, 11, 0), DateTime(2026, 12, 14, 15, 0));
        assert(overlapWindow.size() == 1);
        assert(overlapWindow[0]->getId() == sMorningB);

        const auto dayWindow = studio.queries().sessionsBetween(DateTime(2026, 12, 14, 8, 0), DateTime(2026, 12, 14, 20, 0));
        assert(dayWindow.size() == 3);
        assert(dayWindow[0]->getId() == sMorningB);
        assert(dayWindow[1]->getId() == sMorningA);
        assert(dayWindow[2]->getId() == sAfternoon);
    }

}

static_assert(!std::is_copy_constructible_v<StudioQueries>);
static_assert(!std::is_default_constructible_v<StudioQueries>);
static_assert(!std::is_constructible_v<StudioQueries, Studio&>);
static_assert(!std::is_invocable_v<decltype(&StudioPeople::registerClient), const StudioPeople&, Client>);
static_assert(!std::is_move_constructible_v<StudioQueries>);
static_assert(std::is_same_v<decltype(std::declval<const Studio&>().queries()), const StudioQueries&>);
static_assert(std::is_empty_v<StudioActivity>);
static_assert(std::is_empty_v<StudioCatalog>);
static_assert(std::is_empty_v<StudioOrders>);
static_assert(std::is_empty_v<StudioPeople>);
static_assert(std::is_empty_v<StudioQueries>);
static_assert(std::is_empty_v<StudioSchedule>);
static_assert(std::is_empty_v<StudioStorage>);
static_assert(std::is_empty_v<StudioViewOwner<StudioQueries>>);
static_assert(std::is_move_constructible_v<Studio>);
static_assert(std::is_nothrow_move_constructible_v<Studio>);
static_assert(std::is_nothrow_move_assignable_v<Studio>);
static_assert(std::is_nothrow_destructible_v<Studio>);
static_assert(!std::is_copy_constructible_v<Studio>);

void testStudioViewsAfterMove() {
    Studio original;
    original.people().registerClient(Client(0, "Первый", "+375291111111", "first@example.com", "Band", 0));
    Studio moved(std::move(original));
    assert(!moved.activity().recentActivity().empty());
    original = Studio();
    assert(std::as_const(original).activity().recentActivity().empty());
    original.activity().setActor("система");
    original.people().registerClient(Client(0, "Новый", "+375295555555", "new@example.com", "Band", 0));
    assert(!original.activity().recentActivity().empty());
    assert(moved.queries().clients().size() == 1);
    moved.people().registerClient(Client(0, "Второй", "+375292222222", "second@example.com", "Band", 0));
    assert(moved.queries().clients().size() == 2);
    Studio assigned;
    assigned = std::move(moved);
    assigned.people().registerClient(Client(0, "Третий", "+375293333333", "third@example.com", "Band", 0));
    assert(assigned.queries().clients().size() == 3);
    moved = Studio();
    moved.people().registerClient(Client(0, "Другой", "+375294444444", "other@example.com", "Band", 0));
    assert(moved.queries().clients().size() == 1);
    assert(assigned.queries().clients().size() == 3);
}

void testStudioResourceLifetime() {
    std::weak_ptr<int> retained;
    {
        Studio original;
        auto resource = std::make_shared<int>(1);
        retained = resource;
        original.activity().setLogger([resource](const std::string&) { (void)resource; });
        resource.reset();
        {
            Studio moved(std::move(original));
            assert(!retained.expired());
        }
        assert(retained.expired());
    }
}

int main() {
    testStudioResourceLifetime();
    testStudioViewsAfterMove();
    testInvoicesUnpaid();
    testProjectsOfClientAndEngineer();
    testUpcomingSessions();
    testSessionsBetween();
    std::cout << "OK\n";
    return 0;
}