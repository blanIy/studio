#include <string_view>
#include <cassert>
#include "TestAssertions.h"
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <stdexcept>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "AuthService.h"
#include "CheckoutService.h"
#include "DateTime.h"
#include "DemoData.h"
#include "Exceptions.h"
#include "MockPaymentGateway.h"
#include "OrderService.h"
#include "Permissions.h"
#include "Service.h"
#include "ServiceCatalog.h"
#include "Storage.h"
#include "Studio.h"
#include "Utils.h"

namespace fs = std::filesystem;

namespace {

using testsupport::expectThrows;

using testsupport::near;

const DateTime kNow(2026, 12, 10, 9, 0);
const std::string kTmp = "checkout_test_tmp";
const std::string kMedia = kTmp + "/media";

DateTime at(int day, int hour, int minute = 0) {
    return DateTime(2026, 12, day, hour, minute);
}

void writeFile(const std::string& name, std::size_t size = 16) {
    fs::create_directories(kTmp);
    std::ofstream out(kTmp + "/" + name, std::ios::binary | std::ios::trunc);
    out << std::string(size, 'x');
}

std::string src(const std::string& name) {
    return kTmp + "/" + name;
}

OrderFile file(std::string_view role, const std::string& name) {
    OrderFile f;
    f.role = role;
    f.path = src(name);
    return f;
}

// Платёжный шлюз, который отказывает: проверка, что при отказе ничего не меняется
class DecliningGateway : public IPaymentGateway {
public:
    PaymentResult charge(const PaymentDetails&, double, const std::string&) override {
        ++charges;
        PaymentResult r;
        r.success = false;
        r.message = "недостаточно средств";
        return r;
    }
    void refund(const std::string&, double) override { /* This charge-only test double has no refund state. */ }
    int charges = 0;
};

struct Env {
    Studio st;
    AuthService auth;
    CheckoutService checkout;
    OrderService orders;
    ServiceCatalog catalog;
    int clientId = 0;      // скидка 0
    int discountClient = 0;  // скидка 10%
    int engVolkov = 1;
    int engKim = 2;

    explicit Env(const std::string& media = kMedia)
        : auth(st), checkout(st, auth, media), orders(st, auth), catalog(st, auth) {
        fs::remove_all(kTmp);
        for (const char* n : {"track.wav", "track2.mp3", "ref.flac", "cover.png"}) writeFile(n);
        seedDemoData(st);
        auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        clientId = clientLink(auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
                                                         Client(0, "Артист", "+375293333333", "a1@s.by", "Band", 0)));
        discountClient = clientLink(auth.registerClientAccount("artist2", "Client2@2026", "Client2@2026",
                                                               Client(0, "Скидочный", "+375294444444", "a2@s.by", "Band2", 10)));
        auth.login("admin", "Studio@2026", kNow);
        auth.createStaffAccount("volkov_eng", "Sound#Pass2026", Role::ENGINEER, engVolkov);
        auth.createStaffAccount("kim_eng", "Studio#Pass2026", Role::ENGINEER, engKim);
        auth.logout();
    }

    int clientLink(int userId) const { return st.queries().users().get(userId).getLinkedPersonId(); }
    void as(const std::string& login, const std::string& password) {
        auth.logout();
        auth.login(login, password, kNow);
    }
    void asClient() { as("artist1", "Client1@2026"); }
    void asDiscount() { as("artist2", "Client2@2026"); }
    void asAdmin() { as("admin", "Studio@2026"); }
    void asVolkov() { as("volkov_eng", "Sound#Pass2026"); }
    void asKim() { as("kim_eng", "Studio#Pass2026"); }

    // Запись в зале 1: сервис «Запись трека» (id 1)
    NewOrderItem recording(int day, int hour, double hours = 2.0, std::string_view title = "Мой трек") const {
        NewOrderItem n;
        n.serviceId = 1;
        n.params.roomId = 1;
        n.params.hours = hours;
        n.slotStart = at(day, hour);
        n.details[DetailKey::kTrackTitle] = title;
        n.details[DetailKey::kGenre] = "рок";
        return n;
    }
    NewOrderItem rental(int day, int hour, double hours = 1.0) const {
        NewOrderItem n;
        n.serviceId = 2;
        n.params.roomId = 2;
        n.params.hours = hours;
        n.slotStart = at(day, hour);
        return n;
    }
    // «Сведение и мастеринг», онлайн, тариф «Вокал + готовый минус» (100 за трек)
    NewOrderItem mixingOnline(int tracks = 2, std::string_view title = "Мой трек") const {
        NewOrderItem n;
        n.serviceId = 3;
        n.params.tariffId = 1;
        n.params.tracksCount = tracks;
        n.params.online = true;
        n.details[DetailKey::kTrackTitle] = title;
        n.files.push_back(file(FileRole::kAudio, "track.wav"));
        return n;
    }
    NewOrderItem distribution() const {
        NewOrderItem n;
        n.serviceId = 7;
        n.params.tariffId = 1;  // сингл, 80
        n.details[DetailKey::kReleaseTitle] = "Релиз";
        n.details[DetailKey::kArtist] = "Артист";
        n.files.push_back(file(FileRole::kAudio, "track2.mp3"));
        return n;
    }
};

void testAddItemRulesAndPermissions() {
    Env e;
    // без входа и не клиент
    expectThrows<PermissionDeniedException>([&e] { e.checkout.addItem(e.rental(21, 10), kNow); });
    e.asAdmin();
    expectThrows<PermissionDeniedException>([&e] { e.checkout.addItem(e.rental(21, 10), kNow); });
    e.asVolkov();
    expectThrows<PermissionDeniedException>([&e] { e.checkout.myItems(); });

    e.asClient();
    const size_t sessionsBefore = e.st.queries().sessions().size();
    const int id = e.checkout.addItem(e.recording(21, 12), kNow);
    const OrderItem& item = e.st.queries().orderItems().get(id);
    assert(item.status() == OrderItemStatus::UNPAID && near(item.data().price, 140.0));
    assert(item.data().serviceName == "Запись трека" && item.data().hasSlot && item.data().slotStart == at(21, 12));
    assert(e.st.queries().orders().size() == 1 && e.st.orderOps().openOrderIdOf(e.clientId) == item.getOrderId());
    // неоплаченная позиция не занимает слот и не создаёт сессий
    assert(e.st.queries().sessions().size() == sessionsBefore);
    assert(e.st.schedule().freeSlots(1, 0, at(21, 0), 2.0).front() == at(21, 8));
    assert(e.checkout.unpaidItems().size() == 1 && e.checkout.myItems().size() == 1);

    // проверки позиции
    NewOrderItem n = e.recording(21, 15);
    n.details.erase(DetailKey::kTrackTitle);
    expectThrows<ValidationException>([&e, &n] { e.checkout.addItem(n, kNow); });
    n = e.recording(21, 15);
    n.slotStart.reset();
    expectThrows<ValidationException>([&e, &n] { e.checkout.addItem(n, kNow); });
    expectThrows<ValidationException>([&e] { e.checkout.addItem(e.recording(9, 12), kNow); });    // в прошлом
    expectThrows<ConstraintViolationException>([&e] { e.checkout.addItem(e.recording(21, 7), kNow); });  // до открытия
    expectThrows<ConstraintViolationException>([&e] { e.checkout.addItem(e.recording(21, 23, 2.0), kNow); });
    expectThrows<ValidationException>([&e] { e.checkout.addItem(e.recording(21, 15, 0.25), kNow); });
    n = e.recording(21, 15);
    n.params.roomId = 99;
    expectThrows<NotFoundException>([&e, &n] { e.checkout.addItem(n, kNow); });
    n = e.recording(21, 15);
    n.requestedEngineerId = e.engKim;  // у Ким нет умения «запись»
    expectThrows<ConstraintViolationException>([&e, &n] { e.checkout.addItem(n, kNow); });
    n.requestedEngineerId = e.engVolkov;
    e.checkout.addItem(n, kNow);
    NewOrderItem rent = e.rental(21, 18);
    rent.requestedEngineerId = e.engVolkov;
    expectThrows<ValidationException>([&e, &rent] { e.checkout.addItem(rent, kNow); });
    expectThrows<NotFoundException>([&e] { e.checkout.addItem([] { NewOrderItem x; x.serviceId = 99; return x; }(), kNow); });
    // оборудование: не из этого зала
    n = e.recording(22, 12);
    n.params.rentedEquipmentIds = {9999};
    expectThrows<NotFoundException>([&e, &n] { e.checkout.addItem(n, kNow); });
    // пересечение с другой неоплаченной позицией клиента (другой зал не спасает)
    expectThrows<ConstraintViolationException>([&e] { e.checkout.addItem(e.rental(21, 13), kNow); });
    e.checkout.addItem(e.rental(21, 14), kNow);  // впритык допустимо
    // аренда оборудования входит в цену
    int rentableId = 0;
    for (int eqId : e.st.queries().rooms().get(1).equipmentIds())
        if (e.st.queries().equipment().get(eqId).getRentalFee() > 0.0 && e.st.queries().equipment().get(eqId).isWorking()) rentableId = eqId;
    assert(rentableId != 0);
    n = e.recording(23, 12);
    n.params.rentedEquipmentIds = {rentableId};
    const int withEq = e.checkout.addItem(n, kNow);
    assert(near(e.st.queries().orderItems().get(withEq).data().price, 140.0 + e.st.queries().equipment().get(rentableId).getRentalFee()));

    // отключённая услуга недоступна
    e.asAdmin();
    e.catalog.setActive(2, false);
    e.asClient();
    expectThrows<ConstraintViolationException>([&e] { e.checkout.addItem(e.rental(25, 10), kNow); });
    e.asAdmin();
    e.catalog.setActive(2, true);
    e.asClient();

    // скидка клиента
    e.asDiscount();
    const int d = e.checkout.addItem(e.recording(24, 12), kNow);
    assert(near(e.st.queries().orderItems().get(d).data().price, 126.0));
    assert(e.st.queries().orders().size() == 2);  // у каждого клиента свой открытый заказ
}

void testItemLimitAndRemoval() {
    Env e;
    e.asClient();
    std::vector<int> ids;
    for (int i = 0; i < 20; ++i) ids.push_back(e.checkout.addItem(e.rental(11 + i / 5, 8 + (i % 5) * 3), kNow));
    expectThrows<ConstraintViolationException>([&e] { e.checkout.addItem(e.rental(14, 10), kNow); });
    assert(e.checkout.unpaidItems().size() == 20);
    for (int id : ids) e.checkout.removeItem(id);
    assert(e.st.queries().orders().size() == 0 && e.st.queries().orderItems().size() == 0);  // пустой открытый заказ удалён
    expectThrows<NotFoundException>([&e, &ids] { e.checkout.removeItem(ids.front()); });

    // чужую позицию удалить нельзя
    const int mine = e.checkout.addItem(e.rental(15, 10), kNow);
    e.asDiscount();
    expectThrows<PermissionDeniedException>([&e, &mine] { e.checkout.removeItem(mine); });
    assert(e.checkout.myItems().empty());
}

void testFilesAndTemplates() {
    Env e;
    e.asClient();
    // онлайн-сведение: нужны файлы
    NewOrderItem mix = e.mixingOnline();
    mix.files.clear();
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });
    mix = e.mixingOnline();
    mix.files[0].path = src("missing.wav");
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });
    writeFile("bad.exe");
    mix = e.mixingOnline();
    mix.files[0].path = src("bad.exe");
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });
    mix = e.mixingOnline();
    mix.files.push_back(file(FileRole::kCover, "cover.png"));  // обложка только у дистрибуции
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });
    mix = e.mixingOnline();
    for (int i = 0; i < 10; ++i) mix.files.push_back(file(FileRole::kAudio, "track2.mp3"));
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });  // больше 10 файлов
    mix = e.mixingOnline(7);
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });  // больше 6 треков
    mix = e.mixingOnline(3);
    mix.params.tariffId = 2;
    const int mixId = e.checkout.addItem(mix, kNow);
    assert(near(e.st.queries().orderItems().get(mixId).data().price, 450.0));
    assert(e.st.queries().orderItems().get(mixId).data().tariffName == "Мультитрек");
    assert(e.st.queries().orderItems().get(mixId).data().files[0].sizeBytes == 16);
    assert(!e.st.queries().orderItems().get(mixId).data().hasSlot);
    // у онлайн-позиции нельзя указывать время
    mix = e.mixingOnline();
    mix.slotStart = at(21, 10);
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });
    // огромный файл
    {
        std::ofstream big(src("big.wav"), std::ios::binary | std::ios::trunc);
        big.seekp(OrderFile::kMaxBytes);
        big.put('x');
    }
    mix = e.mixingOnline();
    mix.files[0].path = src("big.wav");
    expectThrows<ValidationException>([&e, &mix] { e.checkout.addItem(mix, kNow); });

    // сведение в студии: слот 2 часа на трек, файлы не нужны
    NewOrderItem off;
    off.serviceId = 3;
    off.params.tariffId = 1;
    off.params.tracksCount = 2;
    off.params.online = false;
    off.params.roomId = 1;
    off.slotStart = at(22, 10);
    off.details[DetailKey::kTrackTitle] = "Сведение в студии";
    const int offId = e.checkout.addItem(off, kNow);
    assert(e.st.queries().orderItems().get(offId).data().hasSlot && near(e.st.queries().orderItems().get(offId).data().price, 200.0));
    off.params.roomId = 0;
    expectThrows<ValidationException>([&e, &off] { e.checkout.addItem(off, kNow); });  // не выбран зал

    // бриф: нужен жанр
    NewOrderItem lyrics;
    lyrics.serviceId = 4;
    lyrics.params.tariffId = 2;  // 250
    expectThrows<ValidationException>([&e, &lyrics] { e.checkout.addItem(lyrics, kNow); });
    lyrics.details[DetailKey::kGenre] = "поп";
    lyrics.details[DetailKey::kMood] = "грустное\nс переносом строки | и разделителем";
    const int lyricsId = e.checkout.addItem(lyrics, kNow);
    assert(near(e.st.queries().orderItems().get(lyricsId).data().price, 250.0));
    lyrics.details[DetailKey::kComment] = std::string(1001, 'a');
    expectThrows<ValidationException>([&e, &lyrics] { e.checkout.addItem(lyrics, kNow); });
    lyrics.details.erase(DetailKey::kComment);
    lyrics.params.tariffId = 99;
    expectThrows<NotFoundException>([&e, &lyrics] { e.checkout.addItem(lyrics, kNow); });

    // релиз: название, исполнитель и хотя бы один аудиофайл; обложка необязательна
    NewOrderItem rel = e.distribution();
    rel.details.erase(DetailKey::kArtist);
    expectThrows<ValidationException>([&e, &rel] { e.checkout.addItem(rel, kNow); });
    rel = e.distribution();
    rel.files.clear();
    rel.files.push_back(file(FileRole::kCover, "cover.png"));
    expectThrows<ValidationException>([&e, &rel] { e.checkout.addItem(rel, kNow); });
    rel = e.distribution();
    rel.files.push_back(file(FileRole::kCover, "cover.png"));
    e.checkout.addItem(rel, kNow);

    // «Песня в подарок»: слот в зале из тарифа, нужны трек и минус
    NewOrderItem gift;
    gift.serviceId = 6;
    gift.params.tariffId = 1;
    gift.slotStart = at(23, 14);
    gift.details[DetailKey::kTrackTitle] = "Подарок";
    expectThrows<ValidationException>([&e, &gift] { e.checkout.addItem(gift, kNow); });  // нет минуса
    gift.files.push_back(file(FileRole::kAudio, "track.wav"));
    gift.params.roomId = 1;
    expectThrows<ValidationException>([&e, &gift] { e.checkout.addItem(gift, kNow); });  // зал не тот, что в тарифе
    gift.params.roomId = 0;
    const int giftId = e.checkout.addItem(gift, kNow);
    assert(e.st.queries().orderItems().get(giftId).data().params.roomId == 2 && near(e.st.queries().orderItems().get(giftId).data().price, 200.0));

    // актуальная цена следует за тарифом
    e.asAdmin();
    {
        Tariff t = e.st.catalog().services().get(3)->tariff(1);
        t.price = 120.0;
        e.catalog.updateTariff(3, t);
    }
    e.asClient();
    assert(near(e.checkout.currentPrice(e.st.queries().orderItems().get(offId)), 240.0));
    assert(near(e.checkout.unpaidTotal({offId}), 240.0));
    assert(near(e.st.queries().orderItems().get(offId).data().price, 200.0));  // сохранённая цена не меняется до оплаты
    expectThrows<NotFoundException>([&e] { e.checkout.unpaidTotal({9999}); });
}

void testCheckoutSuccess() {
    Env e;
    e.asClient();
    const int rec = e.checkout.addItem(e.recording(21, 12), kNow);
    const int mix = e.checkout.addItem(e.mixingOnline(2), kNow);
    const int rel = [&e] {
        NewOrderItem r = e.distribution();
        r.files.push_back(file(FileRole::kCover, "cover.png"));
        return e.checkout.addItem(r, kNow);
    }();
    assert(near(e.checkout.unpaidTotal(), 140.0 + 200.0 + 80.0));

    MockPaymentGateway gateway;
    PaymentDetails card{"4929 3141 5926 5358", "IVAN PETROV", "12/30", "123"};
    const size_t sessionsBefore = e.st.queries().sessions().size();
    const CheckoutResult res = e.checkout.checkout({}, gateway, card, kNow);
    assert(gateway.chargeCount() == 1 && gateway.refundedTransactions().empty());
    assert(card.cardNumber.empty() && card.holder.empty() && card.expiry.empty() && card.cvv.empty());
    assert(near(res.total, 420.0) && res.itemIds.size() == 3 && res.transactionId == "MOCK-1");
    assert(e.st.orderOps().openOrderIdOf(e.clientId) == 0);
    const Order& order = e.st.queries().orders().get(res.orderId);
    assert(order.getStatus() == OrderStatus::PAID && near(order.getTotal(), 420.0) && order.getCreatedAt() == kNow);
    assert(e.checkout.unpaidItems().empty() && e.checkout.myItems().size() == 3);

    // слот: сессия подтверждена, исполнитель подобран по умению, создан проект
    const OrderItem& r = e.st.queries().orderItems().get(rec);
    assert(r.status() == OrderItemStatus::PAID && r.getOrderId() == res.orderId && r.data().sessionId != 0);
    assert(e.st.queries().sessions().size() == sessionsBefore + 1);
    const Session& s = *e.st.queries().sessions().get(r.data().sessionId);
    assert(s.status() == SessionStatus::CONFIRMED && s.type() == SessionType::RECORDING && s.start() == at(21, 12));
    assert(s.engineerId() == e.engVolkov && r.data().engineerId == e.engVolkov && s.roomId() == 1);
    assert(near(s.durationHours(), 2.0) && s.clientId() == e.clientId);
    assert(r.data().projectId != 0 && e.st.queries().projects().get(r.data().projectId).getTitle() == "Мой трек");
    assert(!e.st.schedule().slotIsFree(1, e.clientId, at(21, 13), 1.0));  // слот теперь занят

    // онлайн-сведение: проект общий по названию трека, этап «запись», файл скопирован
    const OrderItem& m = e.st.queries().orderItems().get(mix);
    assert(m.data().sessionId == 0 && m.data().projectId == r.data().projectId && m.status() == OrderItemStatus::PAID);
    assert(e.st.queries().projects().get(m.data().projectId).getStatus() == ProjectStatus::RECORDING);
    assert(m.data().files.size() == 1 && m.data().files[0].path.rfind("orders/" + std::to_string(res.orderId) + "/", 0) == 0);
    assert(fs::is_regular_file(fs::path(kMedia) / m.data().files[0].path) && m.data().files[0].sizeBytes == 16);
    // релиз: файлы и обложка скопированы, исполнителя нет
    const OrderItem& d = e.st.queries().orderItems().get(rel);
    assert(d.data().files.size() == 2 && d.data().engineerId == 0 && d.data().projectId == 0);
    for (const OrderFile& f : d.data().files) assert(fs::is_regular_file(fs::path(kMedia) / f.path));
    // цена зафиксирована на момент покупки
    assert(near(e.st.queries().orderItems().get(mix).data().price, 200.0));

    // история клиента
    assert(e.orders.myOrders().size() == 1);
    assert(e.orders.statusText(r, kNow) == "Запись назначена");
    assert(e.orders.statusText(r, at(21, 12)) == "В процессе");
    assert(e.orders.statusText(r, at(21, 15)) == "Выполнено");
    assert(e.orders.statusText(m, kNow) == "Оплачено");
    // повторная оплата тех же позиций невозможна
    PaymentDetails card2{"4111111111111111", "IVAN", "12/30", "123"};
    expectThrows<ConstraintViolationException>([&e, &rec, &gateway, &card2] { e.checkout.checkout({rec}, gateway, card2, kNow); });
    assert(card2.cvv.empty());
    expectThrows<ConstraintViolationException>([&e, &gateway, &card2] { e.checkout.checkout({}, gateway, card2, kNow); });
    assert(gateway.chargeCount() == 1);
    // данные карты не попадают в файл базы
    const std::string path = kTmp + "/checkout.db";
    Storage::save(e.st, path);
    std::ifstream in(path);
    std::stringstream ss;
    ss << in.rdbuf();
    assert(ss.str().find("4929 3141 5926 5358") == std::string::npos && ss.str().find("IVAN PETROV") == std::string::npos);
}

void testCheckoutUtf8SourceDirectory() {
    Env e;
    e.asClient();
    const fs::path source = fs::path(kTmp) / fs::path(u8"исходники_🎙") / "track.wav";
    fs::create_directories(source.parent_path());
    {
        std::ofstream out(source, std::ios::binary);
        out << "utf8 source payload";
    }
    NewOrderItem item = e.mixingOnline(1);
    const auto utf8 = source.u8string();
    item.files.front().path.assign(utf8.begin(), utf8.end());
    const int itemId = e.checkout.addItem(item, kNow);
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({itemId}, gateway, card, kNow);
    const auto& files = e.st.queries().orderItems().get(itemId).data().files;
    assert(files.size() == 1 && gateway.chargeCount() == 1);
    std::ifstream copied(fs::path(kMedia) / files.front().path, std::ios::binary);
    std::stringstream content;
    content << copied.rdbuf();
    assert(content.str() == "utf8 source payload" && card.cvv.empty());
}

void testPartialCheckoutAndDiscount() {
    Env e;
    e.asDiscount();
    const int a = e.checkout.addItem(e.rental(21, 10, 2.0), kNow);  // 40 * 2 * 0.9 = 72
    const int b = e.checkout.addItem(e.distribution(), kNow);       // 80 * 0.9 = 72
    assert(near(e.st.queries().orderItems().get(a).data().price, 72.0) && near(e.checkout.unpaidTotal(), 144.0));
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    const CheckoutResult res = e.checkout.checkout({b}, gateway, card, kNow);
    assert(near(res.total, 72.0) && e.st.queries().orderItems().get(b).status() == OrderItemStatus::PAID);
    assert(e.st.queries().orderItems().get(a).status() == OrderItemStatus::UNPAID);
    assert(e.st.orderOps().openOrderIdOf(e.discountClient) == e.st.queries().orderItems().get(a).getOrderId());
    assert(near(e.st.queries().orders().get(res.orderId).getDiscountPercent(), 10.0));
    // чужие позиции оплатить нельзя
    e.asClient();
    PaymentDetails card2{"1", "H", "01/30", "1"};
    expectThrows<PermissionDeniedException>([&e, &a, &gateway, &card2] { e.checkout.checkout({a}, gateway, card2, kNow); });
    assert(gateway.chargeCount() == 1);
    // остаток оплачивается отдельным заказом
    e.asDiscount();
    PaymentDetails card3{"1", "H", "01/30", "1"};
    const CheckoutResult res2 = e.checkout.checkout({}, gateway, card3, kNow);
    assert(res2.orderId != res.orderId && near(res2.total, 72.0) && e.st.orderOps().openOrderIdOf(e.discountClient) == 0);
    assert(e.st.queries().sessions().get(e.st.queries().orderItems().get(a).data().sessionId)->engineerId() == 0);  // аренда без инженера
    assert(e.orders.statusText(e.st.queries().orderItems().get(a), kNow) == "Запись назначена");
    assert(e.orders.myOrders().size() == 2);
}

void testCheckoutFailuresChangeNothing() {
    Env e;
    e.asClient();
    const int rec = e.checkout.addItem(e.recording(21, 12), kNow);
    const int mix = e.checkout.addItem(e.mixingOnline(1), kNow);
    const size_t sessions = e.st.queries().sessions().size();
    const size_t requests = e.st.queries().requests().size();
    const size_t projects = e.st.queries().projects().size();
    const auto unchanged = [&e, &sessions, &requests, &projects, &rec, &mix]() {
        assert(e.st.queries().sessions().size() == sessions && e.st.queries().requests().size() == requests && e.st.queries().projects().size() == projects);
        assert(e.st.queries().orderItems().get(rec).status() == OrderItemStatus::UNPAID && e.st.queries().orderItems().get(mix).isUnpaid());
        assert(e.st.queries().orderItems().get(rec).data().sessionId == 0 && e.st.queries().orderItems().get(rec).data().projectId == 0);
        assert(e.st.queries().orders().size() == 1 && e.st.orderOps().openOrderIdOf(e.clientId) == e.st.queries().orderItems().get(rec).getOrderId());
        assert(!fs::exists(fs::path(kMedia) / "orders"));
    };

    // отказ платёжного шлюза
    DecliningGateway declining;
    PaymentDetails card{"4111111111111111", "IVAN", "12/30", "123"};
    expectThrows<PaymentException>([&e, &declining, &card] { e.checkout.checkout({}, declining, card, kNow); });
    assert(declining.charges == 1 && card.cardNumber.empty() && card.cvv.empty());
    unchanged();

    // слот занят после добавления: фаза 1 отклоняет оплату до списания
    e.asAdmin();
    {
        SessionData sd;  // чужая аренда зала 1 в то же время (без звукорежиссёра)
        sd.clientId = e.discountClient;
        sd.engineerId = 0;
        sd.roomId = 1;
        sd.start = at(21, 13);
        sd.durationHours = 1.0;
        e.st.schedule().confirmSession(e.st.schedule().planSession(SessionType::RENTAL, sd, 1));
    }
    e.asClient();
    const size_t sessionsAfterForeign = e.st.queries().sessions().size();
    const size_t projectsAfterForeign = e.st.queries().projects().size();
    MockPaymentGateway gateway;
    PaymentDetails card2{"4111111111111111", "IVAN", "12/30", "123"};
    expectThrows<ScheduleConflictException>([&e, &gateway, &card2] { e.checkout.checkout({}, gateway, card2, kNow); });
    assert(gateway.chargeCount() == 0 && card2.cvv.empty());
    assert(e.st.queries().sessions().size() == sessionsAfterForeign && e.st.queries().projects().size() == projectsAfterForeign);
    assert(e.st.queries().orderItems().get(rec).isUnpaid() && e.st.queries().orderItems().get(mix).isUnpaid());
    // оплатить можно остальное
    e.checkout.removeItem(rec);
    // исчезнувший файл тоже отклоняется до списания
    fs::remove(src("track.wav"));
    PaymentDetails card3{"1", "H", "01/30", "1"};
    expectThrows<ValidationException>([&e, &gateway, &card3] { e.checkout.checkout({}, gateway, card3, kNow); });
    assert(gateway.chargeCount() == 0);
    writeFile("track.wav");
    // услугу отключили после добавления
    e.asAdmin();
    e.catalog.setActive(3, false);
    e.asClient();
    PaymentDetails card4{"1", "H", "01/30", "1"};
    expectThrows<ConstraintViolationException>([&e, &gateway, &card4] { e.checkout.checkout({}, gateway, card4, kNow); });
    assert(gateway.chargeCount() == 0);
}

void testCheckoutRollbackOnFailureInPhaseTwo() {
    Env e(kTmp + "/blocker");
    writeFile("blocker");  // вместо каталога media лежит обычный файл: копирование файлов провалится
    e.asClient();
    const int rec = e.checkout.addItem(e.recording(21, 12, 2.0, "Откат"), kNow);
    const int mix = e.checkout.addItem(e.mixingOnline(1, "Откат"), kNow);
    const size_t sessions = e.st.queries().sessions().size();
    const size_t requests = e.st.queries().requests().size();
    const size_t projects = e.st.queries().projects().size();
    MockPaymentGateway gateway;
    PaymentDetails card{"4111111111111111", "IVAN", "12/30", "123"};
    expectThrows<FileException>([&e, &gateway, &card] { e.checkout.checkout({}, gateway, card, kNow); });
    // платёж возвращён, всё возвращено в исходное состояние
    assert(gateway.chargeCount() == 1 && gateway.refundedTransactions().size() == 1);
    assert(gateway.refundedTransactions()[0] == "MOCK-1" && card.cvv.empty());
    assert(e.st.queries().sessions().size() == sessions && e.st.queries().requests().size() == requests && e.st.queries().projects().size() == projects);
    assert(e.st.queries().orders().size() == 1 && e.st.queries().orders().get(e.st.orderOps().openOrderIdOf(e.clientId)).getStatus() == OrderStatus::OPEN);
    for (int id : {rec, mix}) {
        assert(e.st.queries().orderItems().get(id).isUnpaid() && e.st.queries().orderItems().get(id).data().sessionId == 0);
        assert(e.st.queries().orderItems().get(id).getOrderId() == e.st.orderOps().openOrderIdOf(e.clientId));
    }
    assert(e.st.schedule().slotIsFree(1, e.clientId, at(21, 12), 2.0));
    assert(e.checkout.unpaidItems().size() == 2);
}

// Проверяем и сам возврат, и отсутствие преждевременной записи об успехе.
class RefundProbeFailure : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class RefundProbeGateway : public MockPaymentGateway {
public:
    RefundProbeGateway(const Studio& studio, bool failRefund) : studio_(studio), failRefund_(failRefund) {}

    void refund(const std::string& transactionId, double amount) override {
        ++refundCalls_;
        refundedAmount_ = amount;
        for (const AuditEntry& entry : studio_.activity().auditLog()) {
            if (entry.getText().find("платёж возвращён") != std::string::npos) prematureSuccess_ = true;
        }
        if (failRefund_) throw RefundProbeFailure("refund unavailable");
        MockPaymentGateway::refund(transactionId, amount);
    }

    int refundCalls() const { return refundCalls_; }
    double refundedAmount() const { return refundedAmount_; }
    bool prematureSuccess() const { return prematureSuccess_; }

private:
    int refundCalls_ = 0;
    double refundedAmount_ = 0.0;
    bool prematureSuccess_ = false;
    const Studio& studio_;
    bool failRefund_;
};

void checkCheckoutRefundOutcome(bool failRefund, bool failAudit) {
    Env e(kTmp + "/blocker");
    writeFile("blocker");
    e.asClient();
    const int itemId = e.checkout.addItem(e.distribution(), kNow);
    const double total = e.checkout.unpaidTotal();
    RefundProbeGateway gateway(e.st, failRefund);
    if (failAudit) {
        e.st.activity().setClock([]() -> DateTime { throw RefundProbeFailure("audit unavailable"); });
    }
    PaymentDetails card{"4111111111111111", "IVAN", "12/30", "123"};
    bool originalFailure = false;
    bool refundFailure = false;
    bool nestedFailure = false;
    try {
        e.checkout.checkout({itemId}, gateway, card, kNow);
    }
    catch (const PaymentException& ex) {
        refundFailure = true;
        const std::string message = ex.what();
        assert(message.find("возврат платежа не подтверждён") != std::string::npos);
        assert(message.find("MOCK-1") != std::string::npos);
        try {
            std::rethrow_if_nested(ex);
        }
        catch (const RefundProbeFailure& nested) {
            nestedFailure = std::string(nested.what()) == "refund unavailable";
        }
    }
    catch (const FileException&) {
        originalFailure = true;
    }
    assert(gateway.chargeCount() == 1 && gateway.refundCalls() == 1);
    assert(near(gateway.refundedAmount(), total) && !gateway.prematureSuccess());
    assert(refundFailure == failRefund && nestedFailure == failRefund);
    assert(originalFailure == !failRefund);
    assert(gateway.refundedTransactions().size() == (failRefund ? 0U : 1U));
    assert(card.cardNumber.empty() && card.holder.empty() && card.expiry.empty() && card.cvv.empty());
    assert(e.st.queries().orderItems().get(itemId).isUnpaid() && e.st.queries().orders().size() == 1);
    bool successLogged = false;
    bool failureLogged = false;
    for (const AuditEntry& entry : e.st.activity().auditLog()) {
        successLogged = successLogged || entry.getText().find("платёж возвращён") != std::string::npos;
        failureLogged = failureLogged || entry.getText().find("возврат платежа не подтверждён") != std::string::npos;
    }
    assert(successLogged == (!failRefund && !failAudit));
    assert(failureLogged == (failRefund && !failAudit));
}

void testCheckoutRefundOutcomeAndAuditFailure() {
    for (bool failRefund : {false, true}) {
        for (bool failAudit : {false, true}) {
            checkCheckoutRefundOutcome(failRefund, failAudit);
        }
    }
}

void testOrderServiceQueueAndTasks() {
    Env e;
    e.asClient();
    const int mix = e.checkout.addItem(e.mixingOnline(1), kNow);
    const int rel = e.checkout.addItem(e.distribution(), kNow);
    const int rec = e.checkout.addItem(e.recording(21, 12), kNow);
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({}, gateway, card, kNow);

    // права
    expectThrows<PermissionDeniedException>([&e] { e.orders.queue(); });
    expectThrows<PermissionDeniedException>([&e] { e.orders.myTasks(); });
    e.asVolkov();
    expectThrows<PermissionDeniedException>([&e] { e.orders.queue(); });
    expectThrows<PermissionDeniedException>([&e, &mix] { e.orders.assignExecutor(mix, e.engKim); });
    expectThrows<PermissionDeniedException>([&e] { e.orders.myOrders(); });
    assert(e.orders.myTasks().empty());

    e.asAdmin();
    const auto queue = e.orders.queue();
    assert(queue.size() == 2 && queue[0]->getId() == mix && queue[1]->getId() == rel);  // слотовая позиция не в очереди
    assert(e.orders.allPaidItems().size() == 3);
    expectThrows<ConstraintViolationException>([&e, &mix] { e.orders.assignExecutor(mix, e.engVolkov); });  // нет умения «сведение»
    expectThrows<ConstraintViolationException>([&e, &rec] { e.orders.assignExecutor(rec, e.engVolkov); });  // слот ведёт сессия
    expectThrows<NotFoundException>([&e, &mix] { e.orders.assignExecutor(mix, 99); });
    e.orders.updateTaskBrief(mix, "Новый бриф", "25.12.2026");
    assert(e.st.queries().orderItems().get(mix).detail(DetailKey::kComment) == "Новый бриф");
    assert(e.st.queries().orderItems().get(mix).detail(DetailKey::kDeadline) == "25.12.2026");
    expectThrows<ConstraintViolationException>([&e, rec] { e.orders.updateTaskBrief(rec, "", ""); });
    e.asClient();
    expectThrows<PermissionDeniedException>([&e, mix] { e.orders.updateTaskBrief(mix, "", ""); });
    e.asAdmin();
    e.orders.assignExecutor(mix, e.engKim);
    assert(e.st.queries().orderItems().get(mix).data().engineerId == e.engKim);
    e.orders.assignExecutor(rel, e.engVolkov);  // у дистрибуции требований к умениям нет
    e.orders.assignExecutor(rel, e.engKim);

    e.asVolkov();
    assert(e.orders.myTasks().empty());
    expectThrows<PermissionDeniedException>([&e, &mix] { e.orders.startWork(mix); });
    e.asKim();
    assert(e.orders.myTasks().size() == 2);
    expectThrows<NotFoundException>([&e] { e.orders.finishWork(9999, kNow); });
}

void testOrderStatusFlow() {
    Env e;
    e.asClient();
    const int mix = e.checkout.addItem(e.mixingOnline(1), kNow);
    const int rel = e.checkout.addItem(e.distribution(), kNow);
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({}, gateway, card, kNow);
    e.asAdmin();
    expectThrows<ConstraintViolationException>([&e, &mix] { e.st.orderOps().orderItemMutable(mix).start(); });  // без исполнителя
    e.orders.assignExecutor(mix, e.engKim);
    e.asKim();
    e.orders.startWork(mix);
    assert(e.st.queries().orderItems().get(mix).status() == OrderItemStatus::IN_PROGRESS);
    expectThrows<InvalidStatusTransitionException>([&e, &mix] { e.orders.startWork(mix); });
    e.orders.finishWork(mix, at(11, 10));
    assert(e.st.queries().orderItems().get(mix).status() == OrderItemStatus::DONE && e.st.queries().orderItems().get(mix).data().completedAt == at(11, 10));
    expectThrows<InvalidStatusTransitionException>([&e, &mix] { e.orders.finishWork(mix, at(11, 11)); });
    assert(e.orders.myTasks().size() == 1 && e.orders.myTasks()[0]->status() == OrderItemStatus::DONE);
    e.asAdmin();
    assert(e.orders.queue().size() == 1);
    e.orders.adminFinish(rel, at(12, 9));
    assert(e.st.queries().orderItems().get(rel).status() == OrderItemStatus::DONE && e.orders.queue().empty());
    expectThrows<InvalidStatusTransitionException>([&e, &mix] { e.orders.assignExecutor(mix, e.engKim); });
    e.asClient();
    assert(e.orders.statusText(e.st.queries().orderItems().get(mix), at(12, 0)) == "Выполнено");
}

void testReferentialGuards() {
    Env e;
    e.asClient();
    const int rec = e.checkout.addItem(e.recording(21, 12), kNow);
    e.checkout.addItem(e.mixingOnline(1), kNow);
    // услуга и тариф с позициями (даже неоплаченными) не удаляются
    e.asAdmin();
    expectThrows<ConstraintViolationException>([&e] { e.catalog.removeService(1); });
    expectThrows<ConstraintViolationException>([&e] { e.catalog.removeTariff(3, 1); });
    e.catalog.removeTariff(3, 2);  // тариф без заказов удалить можно
    e.asClient();
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({}, gateway, card, kNow);
    e.asAdmin();
    expectThrows<ConstraintViolationException>([&e] { e.catalog.removeService(1); });
    e.catalog.setActive(1, false);  // отключить можно
    const int projectId = e.st.queries().orderItems().get(rec).data().projectId;
    expectThrows<ConstraintViolationException>([&e, &projectId] { e.st.people().removeProject(projectId); });
    expectThrows<ConstraintViolationException>([&e] { e.st.people().removeClient(e.clientId); });
    // услуга без заказов удаляется
    e.catalog.removeService(2);
    assert(e.st.catalog().services().size() == 6);
}

void testPersistence() {
    Env e;
    e.asClient();
    e.checkout.addItem(e.recording(21, 12), kNow);
    NewOrderItem lyrics;
    lyrics.serviceId = 4;
    lyrics.params.tariffId = 1;
    lyrics.details[DetailKey::kGenre] = "поп";
    lyrics.details[DetailKey::kComment] = "Строка 1\nСтрока 2 | с разделителем\\и слэшем";
    const int lyricsId = e.checkout.addItem(lyrics, kNow);
    MockPaymentGateway lyricsGateway;
    PaymentDetails lyricsCard{"1", "H", "01/30", "1"};
    e.checkout.checkout({lyricsId}, lyricsGateway, lyricsCard, kNow);
    e.asDiscount();
    NewOrderItem rel = e.distribution();
    rel.files.push_back(file(FileRole::kCover, "cover.png"));
    const int relId = e.checkout.addItem(rel, kNow);
    MockPaymentGateway gateway;
    PaymentDetails card{"1", "H", "01/30", "1"};
    e.checkout.checkout({relId}, gateway, card, kNow);
    e.asClient();
    e.checkout.addItem(e.mixingOnline(2, "Для файла"), kNow);

    const std::string path = kTmp + "/orders.db";
    Storage::save(e.st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.queries().orders().size() == e.st.queries().orders().size() && loaded.queries().orderItems().size() == e.st.queries().orderItems().size());
    for (const auto& item : e.st.queries().orderItems()) {
        const OrderItem& other = loaded.queries().orderItems().get(item.getId());
        assert(other.toRecord() == item.toRecord());
        assert(other.data().details == item.data().details && other.data().files.size() == item.data().files.size());
    }
    assert(loaded.queries().orderItems().get(lyricsId).detail(DetailKey::kComment) == lyrics.details[DetailKey::kComment]);
    assert(loaded.orderOps().openOrderIdOf(e.clientId) == e.st.orderOps().openOrderIdOf(e.clientId));
    const std::string path2 = kTmp + "/orders2.db";
    Storage::save(loaded, path2);
    std::ifstream a(path);
    std::ifstream b(path2);
    std::stringstream sa;
    std::stringstream sb;
    sa << a.rdbuf();
    sb << b.rdbuf();
    assert(sa.str() == sb.str());

    // повреждения: чужая позиция, неоплаченная позиция в оплаченном заказе
    auto corruptAndLoad = [&sa](std::string_view from, std::string_view to) {
        std::string text = sa.str();
        const auto pos = text.find(from);
        assert(pos != std::string::npos);
        text.replace(pos, from.size(), to);
        std::ofstream out(kTmp + "/bad.db", std::ios::trunc);
        out << text;
        out.close();
        Studio untouched;
        seedDemoData(untouched);
        const size_t before = untouched.queries().orders().size();
        bool caught = false;
        try {
            Storage::load(untouched, kTmp + "/bad.db");
        }
        catch (const DataCorruptionException&) {
            caught = true;
        }
        assert(caught && untouched.queries().orders().size() == before);
    };
    corruptAndLoad("|UNPAID|", "|PAID|");
    corruptAndLoad("ORDERITEM|1|", "ORDERITEM|1|0|");  // лишнее поле
    {
        std::string text = sa.str();
        const auto pos = text.find("ORDER|");
        const auto end = text.find('\n', pos);
        text.erase(pos, end - pos + 1);  // позиции без своего заказа
        std::ofstream out(kTmp + "/bad2.db", std::ios::trunc);
        out << text;
        out.close();
        Studio untouched;
        expectThrows<DataCorruptionException>([&untouched] { Storage::load(untouched, kTmp + "/bad2.db"); });
    }
}

}  // namespace

int main() {
    testAddItemRulesAndPermissions();
    testItemLimitAndRemoval();
    testFilesAndTemplates();
    testCheckoutSuccess();
    testCheckoutUtf8SourceDirectory();
    testPartialCheckoutAndDiscount();
    testCheckoutFailuresChangeNothing();
    testCheckoutRollbackOnFailureInPhaseTwo();
    testCheckoutRefundOutcomeAndAuditFailure();
    testOrderServiceQueueAndTasks();
    testOrderStatusFlow();
    testReferentialGuards();
    testPersistence();
    fs::remove_all(kTmp);
    std::cout << "OK\n";
    return 0;
}
