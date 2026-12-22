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
        const int c1 = studio.registerClient(Client(0, "Клиент 1", "+375291000001", "c1@test.by", "B1", 0.0));
        const int e1 = studio.registerEngineer(SoundEngineer(0, "Инженер 1", "+375291000002", "e1@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
        const int r1 = studio.registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.createProject(Project(0, c1, "Проект 1", "рок"));

        assert(studio.statistics().invoicesUnpaid == 0);

        const int s1 = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 10, 10, 0), 1.0), 4);
        const int s2 = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 10, 12, 0), 1.0), 4);
        studio.confirmSession(s1);
        studio.confirmSession(s2);

        const int inv1 = studio.issueInvoice(s1);
        studio.issueInvoice(s2);
        assert(studio.statistics().invoicesUnpaid == 2);

        studio.payInvoice(inv1, DateTime(2026, 12, 10, 13, 0));
        assert(studio.statistics().invoicesUnpaid == 1);
    }

    void testProjectsOfClientAndEngineer() {
        Studio studio;
        const int c1 = studio.registerClient(Client(0, "Клиент А", "+375292000001", "ca@test.by", "GA", 0.0));
        const int c2 = studio.registerClient(Client(0, "Клиент Б", "+375292000002", "cb@test.by", "GB", 0.0));
        const int e1 = studio.registerEngineer(SoundEngineer(0, "Инженер А", "+375292000003", "ea@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 4));
        const int e2 = studio.registerEngineer(SoundEngineer(0, "Инженер Б", "+375292000004", "eb@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 4));
        const int r1 = studio.registerRoom(StudioRoom(0, "Зал А", 50.0, 40.0));

        const int p1 = studio.createProject(Project(0, c1, "П1", "рок"));
        const int p2 = studio.createProject(Project(0, c1, "П2", "джаз"));
        const int p3 = studio.createProject(Project(0, c2, "П3", "поп"));

        const auto c1Projects = studio.projectsOfClient(c1);
        assert(c1Projects.size() == 2);
        assert(c1Projects[0]->getId() == p1);
        assert(c1Projects[1]->getId() == p2);

        const auto c2Projects = studio.projectsOfClient(c2);
        assert(c2Projects.size() == 1);
        assert(c2Projects[0]->getId() == p3);

        assert(studio.projectsOfClient(9999).empty());
        assert(studio.projectsOfEngineer(e1).empty());
        assert(studio.projectsOfEngineer(9999).empty());

        const int sForP1 = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 11, 10, 0), 1.0), 3);
        const int sForP2 = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p2, DateTime(2026, 12, 11, 12, 0), 1.0), 3);
        studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c2, e2, r1, p3, DateTime(2026, 12, 11, 14, 0), 1.0), 3);

        auto eng1Projects = studio.projectsOfEngineer(e1);
        assert(eng1Projects.size() == 2);
        assert(eng1Projects[0]->getId() == p1);
        assert(eng1Projects[1]->getId() == p2);

        studio.cancelSession(sForP2);
        eng1Projects = studio.projectsOfEngineer(e1);
        assert(eng1Projects.size() == 1);
        assert(eng1Projects[0]->getId() == p1);

        studio.cancelSession(sForP1);
        assert(studio.projectsOfEngineer(e1).empty());
    }

    void testUpcomingSessions() {
        Studio studio;
        const int c1 = studio.registerClient(Client(0, "К1", "+375293000001", "k1@test.by", "BK1", 0.0));
        const int c2 = studio.registerClient(Client(0, "К2", "+375293000002", "k2@test.by", "BK2", 0.0));
        const int e1 = studio.registerEngineer(SoundEngineer(0, "И1", "+375293000003", "i1@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int e2 = studio.registerEngineer(SoundEngineer(0, "И2", "+375293000004", "i2@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int r1 = studio.registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.createProject(Project(0, c1, "Альбом", "рок"));
        const int p2 = studio.createProject(Project(0, c2, "Сингл", "поп"));

        const DateTime now(2026, 12, 12, 12, 0);

        const int pastId = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 9, 0), 1.0), 2);
        const int laterId = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 16, 0), 1.0), 2);
        const int soonId = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 13, 0), 1.0), 2);
        const int cancelledId = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 12, 14, 30), 1.0), 2);
        const int otherClientId = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c2, e2, r1, p2, DateTime(2026, 12, 12, 15, 0), 1.0), 2);

        (void)pastId;
        (void)otherClientId;
        studio.cancelSession(cancelledId);

        const auto allForC1 = studio.upcomingSessionsOfClient(c1, now, 0);
        assert(allForC1.size() == 2);
        assert(allForC1[0]->getId() == soonId);
        assert(allForC1[1]->getId() == laterId);

        const auto limitedForC1 = studio.upcomingSessionsOfClient(c1, now, 1);
        assert(limitedForC1.size() == 1);
        assert(limitedForC1[0]->getId() == soonId);

        const auto allForE1 = studio.upcomingSessionsOfEngineer(e1, now, 0);
        assert(allForE1.size() == 2);
        assert(allForE1[0]->getId() == soonId);
        assert(allForE1[1]->getId() == laterId);

        const auto limitedForE1 = studio.upcomingSessionsOfEngineer(e1, now, 2);
        assert(limitedForE1.size() == 2);
        assert(studio.upcomingSessionsOfClient(c2, now, 0).size() == 1);
    }

    void testSessionsBetween() {
        Studio studio;
        const int c1 = studio.registerClient(Client(0, "К1", "+375294000001", "k1b@test.by", "B1", 0.0));
        const int e1 = studio.registerEngineer(SoundEngineer(0, "И1", "+375294000002", "i1b@test.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
        const int r1 = studio.registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int p1 = studio.createProject(Project(0, c1, "Проект", "рок"));

        const int sMorningB = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 10, 0), 2.0), 4);
        const int sMorningA = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 10, 0), 1.0), 2);
        const int sCancelled = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 13, 0), 1.0), 2);
        const int sAfternoon = studio.planSession(SessionType::RECORDING,
            makeBaseSessionData(c1, e1, r1, p1, DateTime(2026, 12, 14, 15, 0), 2.0), 3);

        studio.cancelSession(sCancelled);

        assert(studio.sessionsBetween(DateTime(2026, 12, 14, 12, 0), DateTime(2026, 12, 14, 12, 0)).empty());
        assert(studio.sessionsBetween(DateTime(2026, 12, 14, 16, 0), DateTime(2026, 12, 14, 12, 0)).empty());

        const auto overlapWindow = studio.sessionsBetween(DateTime(2026, 12, 14, 11, 0), DateTime(2026, 12, 14, 15, 0));
        assert(overlapWindow.size() == 1);
        assert(overlapWindow[0]->getId() == sMorningB);

        const auto dayWindow = studio.sessionsBetween(DateTime(2026, 12, 14, 8, 0), DateTime(2026, 12, 14, 20, 0));
        assert(dayWindow.size() == 3);
        assert(dayWindow[0]->getId() == sMorningB);
        assert(dayWindow[1]->getId() == sMorningA);
        assert(dayWindow[2]->getId() == sAfternoon);
    }

}

int main() {
    testInvoicesUnpaid();
    testProjectsOfClientAndEngineer();
    testUpcomingSessions();
    testSessionsBetween();
    std::cout << "OK\n";
    return 0;
}