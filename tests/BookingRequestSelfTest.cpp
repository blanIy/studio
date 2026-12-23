#include <string_view>
#include <cassert>
#include "TestAssertions.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "AuthService.h"
#include "BookingRequest.h"
#include "BookingService.h"
#include "DateTime.h"
#include "Equipment.h"
#include "Exceptions.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Storage.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "Utils.h"

namespace {

    using testsupport::expectThrows;

    SessionData makeSessionBase(int clientId, int engineerId, int roomId, int projectId,
        const DateTime& start, double durationHours) {
        SessionData sd;
        sd.clientId = clientId;
        sd.engineerId = engineerId;
        sd.roomId = roomId;
        sd.projectId = projectId;
        sd.start = start;
        sd.durationHours = durationHours;
        return sd;
    }

    RequestData makeRequestBase(int clientId, int projectId, SessionType type, int typeParam,
        const DateTime& desiredStart, double hours) {
        RequestData rd;
        rd.clientId = clientId;
        rd.projectId = projectId;
        rd.type = type;
        rd.typeParam = typeParam;
        rd.desiredStart = desiredStart;
        rd.hours = hours;
        return rd;
    }

    void testNonFiniteRequestHours() {
        const DateTime desired(2026, 12, 11, 14, 0);
        for (double hours : {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity()}) {
            RequestData data = makeRequestBase(1, 1, SessionType::RECORDING, 1, desired, hours);
            expectThrows<ValidationException>([&data] { BookingRequest request(data); });
        }
        for (double hours : {Session::kMinHours, Session::kMaxHours}) {
            const RequestData data = makeRequestBase(1, 1, SessionType::RECORDING, 1, desired, hours);
            const BookingRequest request(data);
            assert(request.getHours() == hours);
        }
        const BookingRequest valid(makeRequestBase(1, 1, SessionType::RECORDING, 1, desired, 1.0));
        auto fields = util::splitRecord(valid.toRecord());
        fields.erase(fields.begin());
        for (const char* hours : {"nan", "inf", "-inf"}) {
            fields[6] = hours;
            expectThrows<ValidationException>([&fields] { BookingRequest::fromFields(fields); });
        }
    }

    void testEntityValidationAndSerialization() {
        const DateTime created(2026, 12, 10, 10, 0);
        const DateTime desired(2026, 12, 11, 14, 0);
        const DateTime decided(2026, 12, 10, 11, 0);

        // Некорректные часы и typeParam
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 0.25);
            d.createdAt = created;
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 12.5);
            d.createdAt = created;
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 0, desired, 2.0);
            d.createdAt = created;
            BookingRequest r(d);
            });

        // Длина комментария и причины решения
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.comment = std::string(BookingRequest::kMaxCommentLength + 1, 'a');
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 0, SessionType::REHEARSAL, 3, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::REJECTED;
            d.decisionNote = std::string(BookingRequest::kMaxDecisionNoteLength + 1, 'b');
            BookingRequest r(d);
            });

        // Инварианты статусов
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::PENDING;
            d.sessionId = 5;
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::PENDING;
            d.decisionNote = "не должно быть";
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::APPROVED;
            d.sessionId = 0;
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::REJECTED;
            d.decisionNote = "";
            BookingRequest r(d);
            });
        expectThrows<ValidationException>([&desired, &created] {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.status = RequestStatus::CANCELLED;
            d.sessionId = 3;
            BookingRequest r(d);
            });

        // Сериализация и десериализация для всех 4 статусов
        RequestData pData = makeRequestBase(2, 5, SessionType::RECORDING, 4, desired, 2.5);
        pData.id = 10;
        pData.preferredRoomId = 1;
        pData.preferredEngineerId = 2;
        pData.comment = "  хочу тёплый звук  ";
        pData.createdAt = created;
        BookingRequest pendingReq(pData);
        assert(pendingReq.getComment() == "хочу тёплый звук");
        const std::string pRec = pendingReq.toRecord();
        const auto pFields = util::splitRecord(pRec);
        assert(pFields[0] == "REQUEST");
        BookingRequest pendingRestored = BookingRequest::fromFields(
            std::vector<std::string>(pFields.begin() + 1, pFields.end()));
        assert(pendingRestored == pendingReq);
        assert(pendingRestored.getStatus() == RequestStatus::PENDING);
        assert(pendingRestored.getComment() == "хочу тёплый звук");

        BookingRequest approvedReq = pendingReq;
        approvedReq.approve(77, decided);
        const auto aFields = util::splitRecord(approvedReq.toRecord());
        BookingRequest approvedRestored = BookingRequest::fromFields(
            std::vector<std::string>(aFields.begin() + 1, aFields.end()));
        assert(approvedRestored.getStatus() == RequestStatus::APPROVED);
        assert(approvedRestored.getSessionId() == 77);
        assert(approvedRestored.getDecidedAt() == decided);

        BookingRequest rejectedReq = pendingReq;
        rejectedReq.reject("  нет свободного окна  ", decided);
        const auto rFields = util::splitRecord(rejectedReq.toRecord());
        BookingRequest rejectedRestored = BookingRequest::fromFields(
            std::vector<std::string>(rFields.begin() + 1, rFields.end()));
        assert(rejectedRestored.getStatus() == RequestStatus::REJECTED);
        assert(rejectedRestored.getDecisionNote() == "нет свободного окна");
        assert(rejectedRestored.getDecidedAt() == decided);

        BookingRequest cancelledReq = pendingReq;
        cancelledReq.cancel(decided);
        const auto cFields = util::splitRecord(cancelledReq.toRecord());
        BookingRequest cancelledRestored = BookingRequest::fromFields(
            std::vector<std::string>(cFields.begin() + 1, cFields.end()));
        assert(cancelledRestored.getStatus() == RequestStatus::CANCELLED);
        assert(cancelledRestored.getDecidedAt() == decided);

        expectThrows<ValidationException>([] {
            BookingRequest::fromFields({ "1", "2", "3", "RECORDING", "2" });
            });

        // Лимиты длины считаются в символах, а не в байтах (кириллица — 2 байта на букву)
        auto repeat = [](std::string_view unit, int n) {
            std::string s;
            for (int i = 0; i < n; ++i) s += unit;
            return s;
        };
        {
            RequestData d = makeRequestBase(1, 1, SessionType::RECORDING, 2, desired, 2.0);
            d.createdAt = created;
            d.comment = repeat("ж", 500);
            BookingRequest ok(d);
            assert(ok.getComment() == d.comment);
            d.comment = repeat("ж", 501);
            expectThrows<ValidationException>([&d] { BookingRequest bad(d); });

            d.comment.clear();
            BookingRequest pend(d);
            BookingRequest okNote = pend;
            okNote.reject(repeat("ф", 300), decided);
            assert(okNote.getStatus() == RequestStatus::REJECTED);
            BookingRequest badNote = pend;
            expectThrows<ValidationException>([&badNote, &repeat, &decided] { badNote.reject(repeat("ф", 301), decided); });
            assert(badNote.getStatus() == RequestStatus::PENDING);
        }
    }

    void testSubmitTransitionsAndApproval() {
        Studio studio;
        const DateTime now(2026, 12, 10, 9, 0);

        const int c1 = studio.people().registerClient(Client(0, "Клиент 1", "+375295000001", "c1@br.by", "B1", 10.0));
        const int c2 = studio.people().registerClient(Client(0, "Клиент 2", "+375295000002", "c2@br.by", "B2", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "Инженер 1", "+375295000003", "e1@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 4));
        const int e2 = studio.people().registerEngineer(SoundEngineer(0, "Инженер 2", "+375295000004", "e2@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 5));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int r2 = studio.people().registerRoom(StudioRoom(0, "Зал 2", 50.0, 40.0));
        const int eq1 = studio.people().registerEquipment(Equipment(0, "Neumann U87", EquipmentType::MIC, 15.0, true, true));
        studio.people().installEquipment(r1, eq1);

        const int pDemo = studio.people().createProject(Project(0, c1, "Демо-проект", "рок", ProjectStatus::DEMO));
        const int pOther = studio.people().createProject(Project(0, c2, "Проект К2", "поп", ProjectStatus::RECORDING));

        // Репетиция без проекта допустима, запись без проекта — нет
        const int reqReh = studio.orderOps().submitRequest(
            makeRequestBase(c1, 0, SessionType::REHEARSAL, 4, DateTime(2026, 12, 10, 12, 0), 2.0), now);
        assert(reqReh > 0);

        expectThrows<ConstraintViolationException>([&studio, &c1, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::RECORDING, 4, DateTime(2026, 12, 10, 15, 0), 2.0), now);
            });

        // Чужой проект запрещён
        expectThrows<ConstraintViolationException>([&studio, &c1, &pOther, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, pOther, SessionType::RECORDING, 4, DateTime(2026, 12, 10, 15, 0), 2.0), now);
            });

        // Сведение на проекте в статусе DEMO запрещено
        expectThrows<ConstraintViolationException>([&studio, &c1, &pDemo, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, pDemo, SessionType::MIXING, 6, DateTime(2026, 12, 10, 15, 0), 2.0), now);
            });

        // Время в прошлом, вне 08-24, через полночь
        expectThrows<ValidationException>([&studio, &c1, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::REHEARSAL, 3, DateTime(2026, 12, 10, 8, 59), 1.0), now);
            });
        expectThrows<ConstraintViolationException>([&studio, &c1, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::REHEARSAL, 3, DateTime(2026, 12, 11, 7, 30), 1.0), now);
            });
        expectThrows<ConstraintViolationException>([&studio, &c1, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::REHEARSAL, 3, DateTime(2026, 12, 11, 22, 0), 3.0), now);
            });

        // Дубликат среди PENDING
        const DateTime slotA(2026, 12, 11, 10, 0);
        const int reqA = studio.orderOps().submitRequest(
            makeRequestBase(c1, 0, SessionType::REHEARSAL, 3, slotA, 2.0), now);
        expectThrows<ConstraintViolationException>([&studio, &c1, &slotA, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::REHEARSAL, 4, slotA, 1.5), now);
            });

        // Лимит PENDING у одного клиента (уже есть reqReh и reqA -> добавим до предела)
        for (std::size_t i = 2; i < Studio::kMaxPendingRequestsPerClient; ++i) {
            const int day = 14 + static_cast<int>((i - 2) / 8);
            const int hour = 8 + static_cast<int>((i - 2) % 8) * 2;
            studio.orderOps().submitRequest(makeRequestBase(c1, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, day, hour, 0), 1.0), now);
        }
        expectThrows<ConstraintViolationException>([&studio, &c1, &now] {
            studio.orderOps().submitRequest(
                makeRequestBase(c1, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 12, 10, 0), 1.0), now);
            });

        // Переходы из не-PENDING и пустая причина отклонения
        studio.orderOps().cancelRequest(reqReh, now);
        expectThrows<InvalidStatusTransitionException>([&studio, &reqReh, &now] {
            studio.orderOps().cancelRequest(reqReh, now);
            });
        expectThrows<InvalidStatusTransitionException>([&studio, &reqReh, &now] {
            studio.orderOps().rejectRequest(reqReh, "поздно", now);
            });
        expectThrows<ValidationException>([&studio, &reqA, &now] {
            studio.orderOps().rejectRequest(reqA, "   ", now);
            });

        // Успешное одобрение с сдвигом времени и длительности
        ApprovalData okApproval;
        okApproval.roomId = r2;
        okApproval.engineerId = e2;
        okApproval.start = DateTime(2026, 12, 11, 11, 0);
        okApproval.hours = 1.5;

        const std::size_t sessionsBeforeOk = studio.queries().sessions().size();
        const int createdSessionId = studio.orderOps().approveRequest(reqA, okApproval, now);
        assert(studio.queries().sessions().size() == sessionsBeforeOk + 1);
        assert(studio.queries().requests().get(reqA).getStatus() == RequestStatus::APPROVED);
        assert(studio.queries().requests().get(reqA).getSessionId() == createdSessionId);
        const Session& createdSession = *studio.queries().sessions().get(createdSessionId);
        assert(createdSession.status() == SessionStatus::CONFIRMED);
        assert(createdSession.start() == DateTime(2026, 12, 11, 11, 0));
        assert(createdSession.durationHours() == 1.5);

        expectThrows<InvalidStatusTransitionException>([&studio, &reqA, &okApproval, &now] {
            studio.orderOps().approveRequest(reqA, okApproval, now);
            });

        // Конфликт занятости при одобрении: заявка остаётся PENDING, осиротевшей сессии нет
        const int reqConflict = studio.orderOps().submitRequest(
            makeRequestBase(c2, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 11, 11, 30), 1.0), now);
        ApprovalData conflictApproval;
        conflictApproval.roomId = r2;
        conflictApproval.engineerId = e2;

        const std::size_t sessionsBeforeConflict = studio.queries().sessions().size();
        expectThrows<ScheduleConflictException>([&studio, &reqConflict, &conflictApproval, &now] {
            studio.orderOps().approveRequest(reqConflict, conflictApproval, now);
            });
        assert(studio.queries().sessions().size() == sessionsBeforeConflict);
        assert(studio.queries().requests().get(reqConflict).getStatus() == RequestStatus::PENDING);

        // Поломка критичного оборудования при одобрении: тоже без осиротевшей сессии
        studio.people().reportBroken(eq1);
        const int reqBroken = studio.orderOps().submitRequest(
            makeRequestBase(c2, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 12, 14, 0), 1.0), now);
        ApprovalData brokenApproval;
        brokenApproval.roomId = r1;
        brokenApproval.engineerId = e1;

        const std::size_t sessionsBeforeBroken = studio.queries().sessions().size();
        expectThrows<EquipmentUnavailableException>([&studio, &reqBroken, &brokenApproval, &now] {
            studio.orderOps().approveRequest(reqBroken, brokenApproval, now);
            });
        assert(studio.queries().sessions().size() == sessionsBeforeBroken);
        assert(studio.queries().requests().get(reqBroken).getStatus() == RequestStatus::PENDING);
    }

    void writeEscapedFields(std::ostream& out, const std::vector<std::string>& fields) {
        bool first = true;
        for (const std::string& field : fields) {
            if (!first) out << '|';
            out << util::escape(field);
            first = false;
        }
    }

    void testAssignmentsCostIntegrityAndStorage() {
        const auto tmpDir = std::filesystem::current_path() / ".selftest_tmp" / "studio_booking_selftest";
        std::filesystem::remove_all(tmpDir);
        std::filesystem::create_directories(tmpDir);

        Studio studio;
        const DateTime now(2026, 12, 10, 8, 0);

        const int c1 = studio.people().registerClient(Client(0, "Клиент А", "+375296000001", "ca@br.by", "BA", 15.0));
        const int c2 = studio.people().registerClient(Client(0, "Клиент Б", "+375296000002", "cb@br.by", "BB", 0.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "Инженер А", "+375296000003", "ea@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{20.0, SoundEngineer::kDefaultPerTrackPercent}, 5));
        const int e2 = studio.people().registerEngineer(SoundEngineer(0, "Инженер Б", "+375296000004", "eb@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 6));
        const int pr1 = studio.people().registerProducer(Producer(0, "Продюсер А", "+375296000005", "pa@br.by", "рок", 35.0));
        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int r2 = studio.people().registerRoom(StudioRoom(0, "Зал 2", 60.0, 48.0));
        const int eqCrit = studio.people().registerEquipment(Equipment(0, "SSL Console", EquipmentType::CONSOLE, 25.0, true, true));
        const int eqRent = studio.people().registerEquipment(Equipment(0, "Telefunken", EquipmentType::MIC, 10.0, false, true));
        studio.people().installEquipment(r1, eqCrit);
        studio.people().installEquipment(r1, eqRent);

        const int p1 = studio.people().createProject(Project(0, c1, "Альбом", "рок", ProjectStatus::MIXING));

        // Занимаем зал r1 и инженера e1 в 10:00..12:00
        const int sBusy = studio.schedule().planSession(
            SessionType::REHEARSAL,
            makeSessionBase(c2, e1, r1, 0, DateTime(2026, 12, 15, 10, 0), 2.0),
            3);
        studio.schedule().confirmSession(sBusy);

        const int reqSlot = studio.orderOps().submitRequest(
            makeRequestBase(c1, p1, SessionType::MIXING, 8, DateTime(2026, 12, 15, 10, 0), 2.0), now);

        // На 10:00..12:00 зал r1 и инженер e1 заняты -> доступны (r2, e2)
        const auto freeList = studio.orderOps().availableAssignments(reqSlot);
        assert(freeList.size() == 1);
        assert(freeList[0].roomId == r2);
        assert(freeList[0].engineerId == e2);

        // Ломаем критичное оборудование в r1 для другого слота (14:00..15:00)
        studio.people().reportBroken(eqCrit);
        const int reqSlot2 = studio.orderOps().submitRequest(
            makeRequestBase(c1, p1, SessionType::MIXING, 4, DateTime(2026, 12, 15, 14, 0), 1.0), now);
        const auto freeList2 = studio.orderOps().availableAssignments(reqSlot2);
        for (const auto& a : freeList2) {
            assert(a.roomId != r1);
        }

        // availableAssignments для не-PENDING -> ConstraintViolationException
        studio.orderOps().rejectRequest(reqSlot2, "перенос", now);
        expectThrows<ConstraintViolationException>([&studio, &reqSlot2] {
            studio.orderOps().availableAssignments(reqSlot2);
            });

        // estimateCost для всех 4 типов сессий со скидкой и арендой
        const std::size_t sessionsBeforeEstimate = studio.queries().sessions().size();
        const std::vector allTypes = {
            SessionType::RECORDING,
            SessionType::MIXING,
            SessionType::MASTERING,
            SessionType::REHEARSAL
        };
        for (std::size_t i = 0; i < allTypes.size(); ++i) {
            const SessionType stType = allTypes[i];
            const DateTime startDt(2026, 12, 16, static_cast<int>(9 + i * 2), 0);
            const std::vector<int> rentals = (stType == SessionType::RECORDING) ? std::vector<int>{ eqRent } : std::vector<int>{};
            const int targetRoom = (stType == SessionType::RECORDING) ? r1 : r2;

            const double est = studio.schedule().estimateCost(stType, 5, 2.0, CostParticipants{targetRoom, e2, c1, pr1}, rentals);

            SessionData sd = makeSessionBase(c1, e2, targetRoom, (stType == SessionType::REHEARSAL ? 0 : p1), startDt, 2.0);
            sd.producerId = pr1;
            sd.rentedEquipmentIds = rentals;
            const int realSessionId = studio.schedule().planSession(stType, std::move(sd), 5);
            const double realCost = studio.schedule().calculateSessionCost(realSessionId);
            studio.schedule().cancelSession(realSessionId);

            assert(est == realCost);
        }
        assert(studio.queries().sessions().size() == sessionsBeforeEstimate + allTypes.size());

        // Неверные id и часы в estimateCost
        expectThrows<NotFoundException>([&studio, &e2] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 1.0, CostParticipants{9999, e2, 0, 0});
            });
        expectThrows<NotFoundException>([&studio, &r2] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 1.0, CostParticipants{r2, 9999, 0, 0});
            });
        expectThrows<NotFoundException>([&studio, &r2, &e2] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 1.0, CostParticipants{r2, e2, 9999, 0});
            });
        expectThrows<NotFoundException>([&studio, &r2, &e2, &c1] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 1.0, CostParticipants{r2, e2, c1, 9999});
            });
        expectThrows<NotFoundException>([&studio, &r2, &e2, &c1] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 1.0, CostParticipants{r2, e2, c1, 0}, { 9999 });
            });
        expectThrows<ValidationException>([&studio, &r2, &e2] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 2, 0.2, CostParticipants{r2, e2, 0, 0});
            });
        expectThrows<ValidationException>([&studio, &r2, &e2] {
            studio.schedule().estimateCost(SessionType::REHEARSAL, 0, 1.0, CostParticipants{r2, e2, 0, 0});
            });

        // Целостность удаления клиента, проекта, инженера и статистика заявок
        const int reqForRemove = studio.orderOps().submitRequest(
            makeRequestBase(c2, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 17, 11, 0), 1.0), now);
        studio.orderOps().rejectRequest(reqForRemove, "тест целостности", now);

        // Заявки в статусах APPROVED и CANCELLED, чтобы в файл попали все четыре статуса
        const int reqApproved = studio.orderOps().submitRequest(
            makeRequestBase(c2, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 18, 11, 0), 1.0), now);
        const int approvedSessionId = studio.orderOps().approveRequest(
            reqApproved, ApprovalData{ r2, e2, 0, {}, std::nullopt, std::nullopt }, now);
        assert(studio.queries().requests().get(reqApproved).getStatus() == RequestStatus::APPROVED);
        assert(studio.queries().requests().get(reqApproved).getSessionId() == approvedSessionId);
        const int reqCancelled = studio.orderOps().submitRequest(
            makeRequestBase(c2, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 18, 15, 0), 1.0), now);
        studio.orderOps().cancelRequest(reqCancelled, now);

        expectThrows<ConstraintViolationException>([&studio, &c2] {
            studio.people().removeClient(c2);
            });
        expectThrows<ConstraintViolationException>([&studio, &p1] {
            studio.people().removeProject(p1);
            });
        expectThrows<ConstraintViolationException>([&studio, &e2] {
            studio.people().removeEngineer(e2);
            });

        const StudioStats st = studio.queries().statistics();
        assert(st.requestsTotal == 5);
        assert(st.requestsPending == 1);

        // Сохранение и загрузка через Storage
        const auto dbPath = tmpDir / "studio_db.txt";
        const auto reportPath = tmpDir / "report.txt";
        Storage::save(studio, dbPath.string());
        Storage::writeReport(studio, reportPath.string());

        Studio loaded;
        Storage::load(loaded, dbPath.string());
        assert(loaded.queries().requests().size() == studio.queries().requests().size());
        assert(loaded.queries().statistics().requestsTotal == 5);
        assert(loaded.queries().statistics().requestsPending == 1);
        for (const auto& r : studio.queries().requests()) {
            const BookingRequest& lr = loaded.queries().requests().get(r.getId());
            assert(lr.getStatus() == r.getStatus());
            assert(lr.getSessionId() == r.getSessionId());
            assert(lr.getDecisionNote() == r.getDecisionNote());
            assert(lr.getDesiredStart() == r.getDesiredStart());
        }

        // Старый файл без REQUEST грузится
        const auto legacyPath = tmpDir / "legacy_db.txt";
        {
            std::string content;
            std::ifstream in(dbPath);
            std::string line;
            while (std::getline(in, line)) {
                if (line.rfind("REQUEST|", 0) != 0) {
                    content += line + '\n';
                }
            }
            std::ofstream out(legacyPath, std::ios::trunc);
            out << content;
        }
        Studio legacyStudio;
        Storage::load(legacyStudio, legacyPath.string());
        assert(legacyStudio.queries().requests().empty());
        assert(legacyStudio.queries().statistics().requestsTotal == 0);

        // Повреждённый файл с несуществующим клиентом в REQUEST -> DataCorruptionException, исходный Studio цел
        const auto badClientPath = tmpDir / "bad_client_db.txt";
        {
            std::ifstream in(dbPath);
            std::ofstream out(badClientPath, std::ios::trunc);
            std::string line;
            while (std::getline(in, line)) {
                if (line.rfind("REQUEST|", 0) == 0) {
                    auto fields = util::splitRecord(line);
                    fields[2] = "99999";
                    writeEscapedFields(out, fields);
                    out << '\n';
                }
                else {
                    out << line << '\n';
                }
            }
        }
        Studio targetStudio;
        const int tc = targetStudio.people().registerClient(Client(0, "Живой", "+375297000001", "live@br.by", "L", 0.0));
        (void)tc;
        expectThrows<DataCorruptionException>([&targetStudio, &badClientPath] {
            Storage::load(targetStudio, badClientPath.string());
            });
        assert(targetStudio.queries().clients().size() == 1);

        // Повреждённый файл с несуществующей сессией в APPROVED REQUEST -> DataCorruptionException
        const auto badSessionPath = tmpDir / "bad_session_db.txt";
        {
            std::ifstream in(dbPath);
            std::ofstream out(badSessionPath, std::ios::trunc);
            std::string line;
            while (std::getline(in, line)) {
                if (line.rfind("REQUEST|", 0) == 0) {
                    auto fields = util::splitRecord(line);
                    if (fields[12] == "APPROVED") {
                        fields[15] = "88888";
                    }
                    writeEscapedFields(out, fields);
                    out << '\n';
                }
                else {
                    out << line << '\n';
                }
            }
        }
        expectThrows<DataCorruptionException>([&targetStudio, &badSessionPath] {
            Storage::load(targetStudio, badSessionPath.string());
            });

        std::filesystem::remove_all(tmpDir);
    }

    void testBookingServicePermissions() {
        Studio studio;
        AuthService auth(studio);
        BookingService svc(studio, auth);
        const DateTime now(2026, 12, 10, 9, 0);

        auth.bootstrapAdmin("admin", "Vault#Key2026", "Vault#Key2026");
        auth.login("admin", "Vault#Key2026", now);

        const int engId = studio.people().registerEngineer(SoundEngineer(0, "Инженер", "+375298000001", "eng@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
        auth.createStaffAccount("eng_user", "Studio#Mix2026", Role::ENGINEER, engId);

        const int r1 = studio.people().registerRoom(StudioRoom(0, "Зал 1", 40.0, 32.0));
        const int e1 = studio.people().registerEngineer(SoundEngineer(0, "Инженер 2", "+375298000002", "eng2@br.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 3));
        (void)e1;
        auth.logout();

        const int client1UserId = auth.registerClientAccount(
            "client1", "Band#Alpha2026", "Band#Alpha2026",
            Client(0, "Клиент Один", "+375298000003", "cl1@br.by", "Band1", 0.0));
        const int client2UserId = auth.registerClientAccount(
            "client2", "Band#Bravo2026", "Band#Bravo2026",
            Client(0, "Клиент Два", "+375298000004", "cl2@br.by", "Band2", 0.0));

        // registerClientAccount возвращает id пользователя; id клиента берём из привязки
        const int client1Id = studio.queries().users().get(client1UserId).getLinkedPersonId();
        const int client2Id = studio.queries().users().get(client2UserId).getLinkedPersonId();

        // Без входа -> AuthenticationException
        expectThrows<AuthenticationException>([&svc] {
            svc.visibleRequests();
            });
        expectThrows<AuthenticationException>([&svc, &client1Id, &now] {
            svc.submit(makeRequestBase(client1Id, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 12, 10, 0), 1.0), now);
            });

        // ENGINEER -> PermissionDeniedException на всё
        auth.login("eng_user", "Studio#Mix2026", now);
        expectThrows<PermissionDeniedException>([&svc] {
            svc.visibleRequests();
            });
        expectThrows<PermissionDeniedException>([&svc] {
            svc.pendingForReview();
            });
        expectThrows<PermissionDeniedException>([&svc, &client1Id, &now] {
            svc.submit(makeRequestBase(client1Id, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 12, 10, 0), 1.0), now);
            });
        auth.logout();

        // CLIENT подаёт только за себя, видит только свои, не может approve/reject, не может отменить чужую
        auth.login("client1", "Band#Alpha2026", now);
        expectThrows<PermissionDeniedException>([&client2Id, &svc, &now] {
            RequestData wrongClientReq = makeRequestBase(client2Id, 0, SessionType::REHEARSAL, 2, DateTime(2026, 12, 12, 10, 0), 1.0);
            svc.submit(wrongClientReq, now);
            });

        const int req1 = svc.submit(
            makeRequestBase(0, 0, SessionType::REHEARSAL, 3, DateTime(2026, 12, 12, 10, 0), 2.0), now);
        assert(studio.queries().requests().get(req1).getClientId() == client1Id);

        assert(svc.visibleRequests().size() == 1);
        expectThrows<PermissionDeniedException>([&svc, &req1, &r1, &engId, &now] {
            svc.approve(req1, ApprovalData{ r1, engId, 0, {}, std::nullopt, std::nullopt }, now);
            });
        expectThrows<PermissionDeniedException>([&svc, &req1, &now] {
            svc.reject(req1, "нельзя", now);
            });
        expectThrows<PermissionDeniedException>([&svc, &req1] {
            svc.availableAssignments(req1);
            });
        expectThrows<PermissionDeniedException>([&svc] {
            svc.pendingForReview();
            });
        auth.logout();

        auth.login("client2", "Band#Bravo2026", now);
        assert(svc.visibleRequests().empty());
        expectThrows<PermissionDeniedException>([&svc, &req1, &now] {
            svc.cancel(req1, now);
            });
        auth.logout();

        // ADMIN видит всё и одобряет
        auth.login("admin", "Vault#Key2026", now);
        assert(svc.visibleRequests().size() == 1);
        assert(svc.pendingForReview().size() == 1);
        const auto assigns = svc.availableAssignments(req1);
        assert(!assigns.empty());

        const int sessId = svc.approve(req1, ApprovalData{ assigns[0].roomId, assigns[0].engineerId, 0, {}, std::nullopt, std::nullopt }, now);
        assert(sessId > 0);
        assert(svc.pendingForReview().empty());
        auth.logout();
    }

}  // namespace

int main() {
    testNonFiniteRequestHours();
    testEntityValidationAndSerialization();
    testSubmitTransitionsAndApproval();
    testAssignmentsCostIntegrityAndStorage();
    testBookingServicePermissions();
    std::cout << "OK\n";
    return 0;
}