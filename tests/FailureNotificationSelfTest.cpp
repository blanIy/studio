#include <algorithm>
#include <format>
#include <cassert>
#include "TestAssertions.h"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "AuthService.h"
#include "CheckoutService.h"
#include "DateTime.h"
#include "DemoData.h"
#include "EquipmentFailureService.h"
#include "Exceptions.h"
#include "MockPaymentGateway.h"
#include "NotificationService.h"
#include "OrderService.h"
#include "Storage.h"
#include "Studio.h"
#include "Utils.h"

namespace fs = std::filesystem;

namespace {

using testsupport::expectThrows;

using testsupport::near;

const DateTime kNow(2026, 12, 10, 9, 0);
const std::string kTmp = "failure_test_tmp";

DateTime at(int day, int hour, int minute = 0) {
    return DateTime(2026, 12, day, hour, minute);
}

std::size_t countOf(const Studio& st, int userId, NotificationType type) {
    std::size_t n = 0;
    for (const auto& x : st.activity().notifications())
        if (x.getUserId() == userId && x.data().type == type) ++n;
    return n;
}

struct Env {
    Studio st;
    AuthService auth;
    CheckoutService checkout;
    OrderService orders;
    NotificationService notes;
    EquipmentFailureService failures;
    int clientId = 0;
    int clientUser = 0;
    int otherClientId = 0;
    int otherUser = 0;
    int adminUser = 0;
    int volkovUser = 0;
    int critical = 0;   // критичное исправное оборудование зала 1
    int rentable = 0;   // арендуемое некритичное оборудование зала 1
    std::vector<int> spares;

    Env() : auth(st), checkout(st, auth, kTmp + "/media"), orders(st, auth), notes(st, auth), failures(st, auth) {
        fs::remove_all(kTmp);
        fs::create_directories(kTmp);
        seedDemoData(st);
        adminUser = auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        clientUser = auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
                                                Client(0, "Артист", "+375293333333", "a1@s.by", "Band", 0));
        clientId = st.queries().users().get(clientUser).getLinkedPersonId();
        otherUser = auth.registerClientAccount("artist2", "Client2@2026", "Client2@2026",
                                               Client(0, "Другой", "+375294444444", "a2@s.by", "Band2", 0));
        otherClientId = st.queries().users().get(otherUser).getLinkedPersonId();
        auth.login("admin", "Studio@2026", kNow);
        volkovUser = auth.createStaffAccount("volkov_eng", "Sound#Pass2026", Role::ENGINEER, 1);
        auth.createStaffAccount("kim_eng", "Studio#Pass2026", Role::ENGINEER, 2);
        auth.logout();
        for (int eqId : st.queries().rooms().get(1).equipmentIds()) {
            const Equipment& eq = st.queries().equipment().get(eqId);
            if (!eq.isWorking()) continue;
            if (eq.isCritical() && critical == 0 && hasSpare(eq)) {
                critical = eqId;
            }
            if (!eq.isCritical() && eq.getRentalFee() > 0.0 && rentable == 0 && hasSpare(eq)) {
                rentable = eqId;
            }
        }
        assert(critical != 0 && rentable != 0);
        for (const auto& e : st.queries().equipment())
            if (st.schedule().roomOfEquipment(e.getId()) == 0) spares.push_back(e.getId());
        assert(spares.size() == 4);
    }

    bool hasSpare(const Equipment& eq) const {
        return std::ranges::any_of(st.queries().equipment(), [this, &eq](const Equipment& candidate) {
            return candidate.getType() == eq.getType() && candidate.getId() != eq.getId() &&
                   st.schedule().roomOfEquipment(candidate.getId()) == 0;
        });
    }

    void as(const std::string& login, const std::string& pw) {
        auth.logout();
        auth.login(login, pw, kNow);
    }
    void asAdmin() { as("admin", "Studio@2026"); }
    void asClient() { as("artist1", "Client1@2026"); }
    void asOther() { as("artist2", "Client2@2026"); }
    void asVolkov() { as("volkov_eng", "Sound#Pass2026"); }

    void breakSpares() {
        for (int id : spares) st.people().reportBroken(id);
    }

    // Оплаченная запись клиента 1 в зале 1 на 2 часа; возвращает id позиции
    int bookRecording(int day, int hour, std::vector<int> rented = {}) {
        asClient();
        NewOrderItem n;
        n.serviceId = 1;
        n.params.roomId = 1;
        n.params.hours = 2.0;
        n.params.rentedEquipmentIds = std::move(rented);
        n.slotStart = at(day, hour);
        n.details[DetailKey::kTrackTitle] = std::format("Трек {}-{}", std::to_string(day), std::to_string(hour));
        n.details[DetailKey::kGenre] = "рок";
        const int id = checkout.addItem(n, kNow);
        MockPaymentGateway g;
        PaymentDetails card{"1", "H", "01/30", "1"};
        checkout.checkout({id}, g, card, kNow);
        return id;
    }

    int sessionOf(int itemId) const { return st.queries().orderItems().get(itemId).data().sessionId; }

    int foreignRental(int roomId, const DateTime& start, double hours) {
        SessionData sd;
        sd.clientId = otherClientId;
        sd.engineerId = 0;
        sd.roomId = roomId;
        sd.start = start;
        sd.durationHours = hours;
        const int id = st.schedule().planSession(SessionType::RENTAL, sd, 1);
        st.schedule().confirmSession(id);
        return id;
    }
};

void testCheckoutNotificationsAndRollback() {
    Env e;
    e.bookRecording(21, 12);
    // клиент получил подтверждение оплаты, звукорежиссёр — задание
    assert(countOf(e.st, e.clientUser, NotificationType::PAYMENT_CONFIRMED) == 1);
    assert(countOf(e.st, e.volkovUser, NotificationType::TASK_ASSIGNED) == 1);
    assert(countOf(e.st, e.adminUser, NotificationType::NEW_QUEUE_ORDER) == 0);  // слотовая позиция в очередь не идёт

    // позиция без слота: уведомление администратору
    e.asClient();
    NewOrderItem rel;
    rel.serviceId = 7;
    rel.params.tariffId = 1;
    rel.details[DetailKey::kReleaseTitle] = "Релиз";
    rel.details[DetailKey::kArtist] = "Артист";
    {
        std::ofstream out(kTmp + "/t.wav", std::ios::binary);
        out << "x";
    }
    OrderFile f;
    f.role = FileRole::kAudio;
    f.path = kTmp + "/t.wav";
    rel.files.push_back(f);
    const int id = e.checkout.addItem(rel, kNow);
    MockPaymentGateway g;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({id}, g, card, kNow);
    assert(countOf(e.st, e.adminUser, NotificationType::NEW_QUEUE_ORDER) == 1);
    assert(countOf(e.st, e.clientUser, NotificationType::PAYMENT_CONFIRMED) == 2);

    // при откате оформления уведомления не остаются
    Env r;
    r.asClient();
    NewOrderItem n;
    n.serviceId = 1;
    n.params.roomId = 1;
    n.params.hours = 2.0;
    n.slotStart = at(21, 12);
    n.details[DetailKey::kTrackTitle] = "Откат";
    const int rec = r.checkout.addItem(n, kNow);
    NewOrderItem mix;
    mix.serviceId = 3;
    mix.params.tariffId = 1;
    mix.params.tracksCount = 1;
    mix.params.online = true;
    mix.details[DetailKey::kTrackTitle] = "Откат";
    {
        std::ofstream out(kTmp + "/t2.wav", std::ios::binary);
        out << "x";
    }
    OrderFile mf;
    mf.role = FileRole::kAudio;
    mf.path = kTmp + "/t2.wav";
    mix.files.push_back(mf);
    r.checkout.addItem(mix, kNow);
    {
        std::ofstream blocker(kTmp + "/blocker");
        blocker << "x";
    }
    CheckoutService broken(r.st, r.auth, kTmp + "/blocker");
    const std::size_t before = r.st.activity().notifications().size();
    MockPaymentGateway g2;
    PaymentDetails c2{"1", "H", "01/30", "1"};
    expectThrows<FileException>([&broken, &g2, &c2] { broken.checkout({}, g2, c2, kNow); });
    assert(r.st.activity().notifications().size() == before);
    assert(r.st.queries().orderItems().get(rec).isUnpaid());
}

void testNotificationService() {
    Env e;
    const int item = e.bookRecording(11, 12);  // запись завтра в 12:00 относительно «now» = 10 декабря 09:00? нет, через день
    (void)item;
    // без входа
    e.auth.logout();
    expectThrows<PermissionDeniedException>([&e] { e.notes.mine(); });
    e.asClient();
    const auto mine = e.notes.mine();
    assert(mine.size() == 1 && mine[0]->data().type == NotificationType::PAYMENT_CONFIRMED && !mine[0]->isRead());
    assert(e.notes.unreadCount() == 1);
    e.asOther();
    assert(e.notes.mine().empty() && e.notes.unreadCount() == 0);
    expectThrows<PermissionDeniedException>([&e, &mine] { e.notes.markRead(mine[0]->getId()); });
    e.asClient();
    e.notes.markRead(mine[0]->getId());
    assert(e.notes.unreadCount() == 0 && e.st.activity().notifications().get(mine[0]->getId()).isRead());

    // напоминания: сеанс 11 декабря 12:00, сейчас 10 декабря 09:00 — это через 27 часов, рано
    assert(e.notes.generateReminders(kNow) == 0);
    const DateTime later(2026, 12, 10, 13, 0);  // до сеанса 23 часа
    assert(e.notes.generateReminders(later) == 1);
    assert(e.notes.generateReminders(later) == 0);  // повторно не дублируется
    assert(e.notes.unreadCount() == 1);
    assert(e.notes.mine().front()->data().type == NotificationType::SESSION_REMINDER);
    // у звукорежиссёра такое же напоминание
    e.asVolkov();
    assert(e.notes.generateReminders(later) == 1);
    // администратору напоминания не создаются
    e.asAdmin();
    assert(e.notes.generateReminders(later) == 0);
    // другой клиент не получает чужих напоминаний
    e.asOther();
    assert(e.notes.generateReminders(later) == 0);
    // сеанс перенесли: напоминание о новом времени создаётся заново
    e.asAdmin();
    e.st.schedule().rescheduleSession(e.sessionOf(item), at(11, 15), "Сдвиг", later);
    e.asClient();
    assert(e.notes.generateReminders(later) == 0);                    // новое время ещё дальше 24 часов
    assert(e.notes.generateReminders(DateTime(2026, 12, 10, 16, 0)) == 1);
    e.notes.markAllRead();
    assert(e.notes.unreadCount() == 0);
}

void testAdminSessionEditsNotify() {
    Env e;
    const int item = e.bookRecording(21, 12);
    const int sid = e.sessionOf(item);
    e.asAdmin();
    e.st.schedule().rescheduleSession(sid, at(21, 15), "Сдвиг по просьбе студии", kNow);
    assert(countOf(e.st, e.clientUser, NotificationType::SESSION_RESCHEDULED) == 1);
    assert(countOf(e.st, e.volkovUser, NotificationType::SESSION_RESCHEDULED) == 1);
    // замена инженера: клиенту, новому и прежнему инженеру
    e.st.people().registerEngineer(SoundEngineer(0, "Третий", "+375291000009", "t@s.by", SkillSet{Skill::RECORDING}, EngineerRates{20.0, SoundEngineer::kDefaultPerTrackPercent}, 2));
    e.auth.createStaffAccount("third_eng", "Third#Pass2026", Role::ENGINEER, 3);
    e.st.schedule().reassignSession(sid, 3, "Болезнь", kNow);
    assert(countOf(e.st, e.clientUser, NotificationType::SESSION_REASSIGNED) == 1);
    assert(countOf(e.st, e.volkovUser, NotificationType::SESSION_REASSIGNED) == 1);
    int thirdUser = 0;
    for (const auto& u : e.st.queries().users())
        if (u.getLogin() == "third_eng") thirdUser = u.getId();
    assert(countOf(e.st, thirdUser, NotificationType::TASK_ASSIGNED) == 1);
    // отмена: уведомления и полный возврат
    e.st.schedule().cancelSessionByAdmin(sid, "Зал закрыт", kNow);
    assert(countOf(e.st, e.clientUser, NotificationType::SESSION_CANCELLED) == 1);
    assert(countOf(e.st, e.clientUser, NotificationType::REFUND) == 1);
    const OrderItem& it = e.st.queries().orderItems().get(item);
    assert(it.status() == OrderItemStatus::REFUNDED && near(it.data().refundedAmount, it.data().price));
    assert(e.orders.statusText(it, kNow) == "Возврат");
}

void testFailureLevel1Spare() {
    Env e;
    const int item = e.bookRecording(21, 12, {e.rentable});
    const int sid = e.sessionOf(item);
    const std::size_t clientNotes = e.st.activity().notifications().size();
    // критичное оборудование зала заменяется запасным
    e.st.people().reportBroken(e.critical);
    const FailureReport rep = e.failures.handle(e.critical, kNow);
    assert(rep.sessionsAffected == 1 && rep.actions.size() == 1);
    assert(rep.actions[0].kind == FailureAction::Kind::EQUIPMENT_REPLACED);
    const int spare = rep.actions[0].spareId;
    assert(e.st.schedule().roomOfEquipment(e.critical) == 0 && e.st.schedule().roomOfEquipment(spare) == 1);
    assert(e.st.queries().equipment().get(spare).getType() == e.st.queries().equipment().get(e.critical).getType());
    assert(e.st.queries().sessions().get(sid)->roomId() == 1 && e.st.queries().sessions().get(sid)->status() == SessionStatus::CONFIRMED);
    assert(countOf(e.st, e.clientUser, NotificationType::ROOM_CHANGED) == 0);
    assert(countOf(e.st, e.adminUser, NotificationType::EQUIPMENT_FAILURE) == 1);
    assert(e.st.activity().notifications().size() == clientNotes + 1);  // только сообщение администратору
    assert(e.st.schedule().roomIsUsable(1));
    // арендованная позиция заменяется запасной, в сессии подставляется запасная
    e.st.people().reportBroken(e.rentable);
    const FailureReport rep2 = e.failures.handle(e.rentable, kNow);
    assert(rep2.actions[0].kind == FailureAction::Kind::EQUIPMENT_REPLACED);
    const auto& rented = e.st.queries().sessions().get(sid)->rentedEquipmentIds();
    assert(rented.size() == 1 && rented[0] == rep2.actions[0].spareId && e.st.schedule().roomOfEquipment(rented[0]) == 1);
    // исправное оборудование обрабатывать нельзя
    expectThrows<ConstraintViolationException>([&e, &rented] { e.failures.handle(rented[0], kNow); });
    // поломка, не затрагивающая будущие сессии
    const int stockItem = [&e] {
        for (const auto& x : e.st.queries().equipment())
            if (x.isWorking() && e.st.schedule().roomOfEquipment(x.getId()) == 0) return x.getId();
        return 0;
    }();
    e.st.people().reportBroken(stockItem);
    const FailureReport none = e.failures.handle(stockItem, kNow);
    assert(none.sessionsAffected == 0 && none.actions[0].kind == FailureAction::Kind::NO_IMPACT);
}

void testFailureRentalRemoved() {
    Env e;
    const int item = e.bookRecording(21, 12, {e.rentable});
    const int sid = e.sessionOf(item);
    e.breakSpares();
    e.st.people().reportBroken(e.rentable);
    const FailureReport rep = e.failures.handle(e.rentable, kNow);
    assert(rep.actions.size() == 1 && rep.actions[0].kind == FailureAction::Kind::RENTAL_REMOVED);
    const double fee = e.st.queries().equipment().get(e.rentable).getRentalFee();
    assert(near(rep.actions[0].refund, fee));
    assert(e.st.queries().sessions().get(sid)->rentedEquipmentIds().empty());
    assert(near(e.st.queries().orderItems().get(item).data().refundedAmount, fee));
    assert(e.st.queries().orderItems().get(item).status() == OrderItemStatus::PAID);
    assert(countOf(e.st, e.clientUser, NotificationType::REFUND) == 1);
    assert(e.st.queries().sessions().get(sid)->roomId() == 1);
}

void testFailureRoomChange() {
    Env e;
    const int item = e.bookRecording(21, 12);
    const int sid = e.sessionOf(item);
    e.breakSpares();
    e.st.people().reportBroken(e.critical);
    const FailureReport rep = e.failures.handle(e.critical, kNow);
    assert(rep.actions.size() == 1 && rep.actions[0].kind == FailureAction::Kind::ROOM_CHANGED && rep.actions[0].roomId == 2);
    const Session& s = *e.st.queries().sessions().get(sid);
    assert(s.roomId() == 2 && s.start() == at(21, 12) && s.status() == SessionStatus::CONFIRMED);
    assert(s.adminAction() == AdminAction::ROOM_CHANGED);
    // зал B дешевле: 70 - 50 за час, 2 часа = 40
    assert(near(rep.actions[0].refund, 40.0) && near(e.st.queries().orderItems().get(item).data().refundedAmount, 40.0));
    assert(countOf(e.st, e.clientUser, NotificationType::ROOM_CHANGED) == 1);
    assert(countOf(e.st, e.volkovUser, NotificationType::ROOM_CHANGED) == 1);
    assert(e.orders.statusText(e.st.queries().orderItems().get(item), kNow) == "Запись назначена (зал заменён студией)");
    // арендованное оборудование, которого нет в новом зале, снимается с возвратом
    Env e2;
    const int item2 = e2.bookRecording(21, 12, {e2.rentable});
    e2.breakSpares();
    e2.st.people().reportBroken(e2.critical);
    const FailureReport rep2 = e2.failures.handle(e2.critical, kNow);
    assert(rep2.actions[0].kind == FailureAction::Kind::ROOM_CHANGED);
    assert(e2.st.queries().sessions().get(e2.sessionOf(item2))->rentedEquipmentIds().empty());
    assert(near(rep2.actions[0].refund, 40.0 + e2.st.queries().equipment().get(e2.rentable).getRentalFee()));
}

void testFailureOfferAcceptDeclineExpire() {
    // --- принять новое время
    Env e;
    const int item = e.bookRecording(21, 12);
    const int sid = e.sessionOf(item);
    e.foreignRental(2, at(21, 12), 2.0);  // зал B занят на то же время
    e.breakSpares();
    e.st.people().reportBroken(e.critical);
    const FailureReport rep = e.failures.handle(e.critical, kNow);
    assert(rep.actions.size() == 1 && rep.actions[0].kind == FailureAction::Kind::OFFER_CREATED);
    const int offerId = rep.actions[0].offerId;
    const RescheduleOffer& offer = e.st.activity().offers().get(offerId);
    assert(offer.isOpen() && offer.data().options.size() == 3 && offer.data().itemId == item);
    assert(offer.data().options[0].start == at(21, 8) && offer.data().options[0].roomId == 2);
    assert(offer.data().options[2].start == at(21, 9));
    assert(e.st.queries().orderItems().get(item).status() == OrderItemStatus::AWAITING_CLIENT);
    assert(e.st.queries().sessions().get(sid)->status() == SessionStatus::CONFIRMED && e.st.queries().sessions().get(sid)->roomId() == 1);
    assert(countOf(e.st, e.clientUser, NotificationType::RESCHEDULE_OFFER) == 1);
    assert(e.orders.statusText(e.st.queries().orderItems().get(item), kNow) == "Ждёт решения клиента");

    // права: чужой клиент, администратор и гость не могут отвечать
    e.asOther();
    expectThrows<PermissionDeniedException>([&e, &offerId] { e.failures.acceptOffer(offerId, 0, kNow); });
    e.asAdmin();
    expectThrows<PermissionDeniedException>([&e, &offerId] { e.failures.acceptOffer(offerId, 0, kNow); });
    assert(e.failures.openOffers().size() == 1);
    e.asClient();
    assert(e.failures.myOffers().size() == 1);
    expectThrows<ValidationException>([&e, &offerId] { e.failures.acceptOffer(offerId, 3, kNow); });
    // выбранное окно успели занять: ответ отклоняется, предложение остаётся открытым
    e.foreignRental(2, at(21, 10, 30), 1.0);
    expectThrows<ScheduleConflictException>([&e, &offerId] { e.failures.acceptOffer(offerId, 2, kNow); });
    assert(e.st.activity().offers().get(offerId).isOpen() && e.st.queries().sessions().get(sid)->roomId() == 1);
    assert(e.st.queries().orderItems().get(item).status() == OrderItemStatus::AWAITING_CLIENT);
    e.failures.acceptOffer(offerId, 0, kNow);
    const Session& s = *e.st.queries().sessions().get(sid);
    assert(s.roomId() == 2 && s.start() == at(21, 8) && s.status() == SessionStatus::CONFIRMED);
    assert(e.st.activity().offers().get(offerId).data().status == OfferStatus::ACCEPTED && e.st.activity().offers().get(offerId).data().chosenIndex == 0);
    assert(e.st.queries().orderItems().get(item).status() == OrderItemStatus::PAID);
    assert(near(e.st.queries().orderItems().get(item).data().refundedAmount, 40.0));  // разница в цене зала
    assert(countOf(e.st, e.adminUser, NotificationType::OFFER_ANSWERED) == 1);
    expectThrows<InvalidStatusTransitionException>([&e, &offerId] { e.failures.acceptOffer(offerId, 0, kNow); });

    // --- вернуть деньги
    Env d;
    const int item2 = d.bookRecording(21, 12);
    d.foreignRental(2, at(21, 12), 2.0);
    d.breakSpares();
    d.st.people().reportBroken(d.critical);
    const int offer2 = d.failures.handle(d.critical, kNow).actions[0].offerId;
    d.asClient();
    d.failures.declineOffer(offer2, kNow);
    assert(d.st.activity().offers().get(offer2).data().status == OfferStatus::REFUNDED);
    assert(d.st.queries().sessions().get(d.sessionOf(item2))->status() == SessionStatus::CANCELLED);
    const OrderItem& refunded = d.st.queries().orderItems().get(item2);
    assert(refunded.status() == OrderItemStatus::REFUNDED && near(refunded.data().refundedAmount, 140.0));
    assert(countOf(d.st, d.clientUser, NotificationType::REFUND) == 1);
    assert(d.st.schedule().slotIsFree(1, d.clientId, at(21, 12), 2.0));  // слот освобождён

    // --- не ответил до начала сеанса
    Env x;
    const int item3 = x.bookRecording(21, 12);
    x.foreignRental(2, at(21, 12), 2.0);
    x.breakSpares();
    x.st.people().reportBroken(x.critical);
    const int offer3 = x.failures.handle(x.critical, kNow).actions[0].offerId;
    assert(x.failures.processExpiredOffers(at(21, 11)) == 0);  // сеанс ещё не начался
    assert(x.st.activity().offers().get(offer3).isOpen());
    assert(x.failures.processExpiredOffers(at(21, 12)) == 1);
    assert(x.st.activity().offers().get(offer3).data().status == OfferStatus::EXPIRED);
    assert(x.st.queries().sessions().get(x.sessionOf(item3))->status() == SessionStatus::CANCELLED);
    assert(x.st.queries().orderItems().get(item3).status() == OrderItemStatus::REFUNDED);
    assert(x.failures.processExpiredOffers(at(21, 13)) == 0);

    // --- нет свободных окон: предложение без вариантов, вернуть деньги можно
    Env n;
    const int item4 = n.bookRecording(21, 12);
    for (int day = 21; day <= 29; ++day) n.foreignRental(2, at(day, 8), 12.0);
    for (int day = 21; day <= 29; ++day) n.foreignRental(2, at(day, 20), 4.0);
    n.breakSpares();
    n.st.people().reportBroken(n.critical);
    const int offer4 = n.failures.handle(n.critical, kNow).actions[0].offerId;
    assert(n.st.activity().offers().get(offer4).data().options.empty());
    n.asClient();
    expectThrows<ValidationException>([&n, &offer4] { n.failures.acceptOffer(offer4, 0, kNow); });
    n.failures.declineOffer(offer4, kNow);
    assert(n.st.queries().orderItems().get(item4).status() == OrderItemStatus::REFUNDED);
}

void testFailureLogAndPersistence() {
    Env e;
    const int item = e.bookRecording(21, 12);
    e.foreignRental(2, at(21, 12), 2.0);
    e.breakSpares();
    e.st.people().reportBroken(e.critical);
    e.failures.handle(e.critical, kNow);
    const std::string path = kTmp + "/failure.db";
    Storage::save(e.st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.activity().offers().size() == 1 && loaded.activity().notifications().size() == e.st.activity().notifications().size());
    assert(loaded.activity().auditLog().size() == e.st.activity().auditLog().size());
    assert(loaded.activity().offers().begin()->toRecord() == e.st.activity().offers().begin()->toRecord());
    assert(loaded.queries().orderItems().get(item).status() == OrderItemStatus::AWAITING_CLIENT);
    const std::string path2 = kTmp + "/failure2.db";
    Storage::save(loaded, path2);
    std::ifstream a(path);
    std::ifstream b(path2);
    std::stringstream sa;
    std::stringstream sb;
    sa << a.rdbuf();
    sb << b.rdbuf();
    assert(sa.str() == sb.str());
    // повреждённое предложение: ссылка на несуществующую сессию
    std::string text = sa.str();
    const auto pos = text.find("OFFER|1|");
    assert(pos != std::string::npos);
    text.replace(pos, 8, "OFFER|1|999");
    std::ofstream out(kTmp + "/bad.db", std::ios::trunc);
    out << text;
    out.close();
    Studio untouched;
    expectThrows<DataCorruptionException>([&untouched] { Storage::load(untouched, kTmp + "/bad.db"); });
}

}  // namespace

int main() {
    testCheckoutNotificationsAndRollback();
    testNotificationService();
    testAdminSessionEditsNotify();
    testFailureLevel1Spare();
    testFailureRentalRemoved();
    testFailureRoomChange();
    testFailureOfferAcceptDeclineExpire();
    testFailureLogAndPersistence();
    fs::remove_all(kTmp);
    std::cout << "OK\n";
    return 0;
}
