#include "DemoData.h"

#include <cstdio>
#include <string_view>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

#include "AuthService.h"
#include "CheckoutService.h"
#include "Exceptions.h"
#include "MockPaymentGateway.h"
#include "PasswordHasher.h"

namespace {

struct ClientSeed {
    const char* login;
    const char* name;
    const char* phone;
    const char* email;
    const char* band;
    double discount;
};

struct EngineerSeed {
    const char* login;
    const char* name;
    const char* phone;
    const char* email;
    SkillSet skills;
    double rate;
    int years;
    double percent;
};

enum class Kind { RECORDING, RENTAL, LYRICS, BEAT, TURNKEY };

struct OrderSeed {
    int client;       // индекс в kClients
    Kind kind;
    int day;          // смещение от сегодняшнего дня (отрицательное: прошлое)
    int hour;         // начало слота (для слотовых услуг)
    double hours;
    int room;         // 0 = первый зал, 1 = второй, 2 = зал C
    bool producer;
    bool rent;        // арендовать первое доступное оборудование зала
    const char* title;
    const char* genre;
    int tariff;       // индекс тарифа (для LYRICS, BEAT, TURNKEY)
    int progress;     // для заданий без слота: 0 в очереди, 1 назначено, 2 в работе, 3 выполнено
};

const std::array<ClientSeed, 10> kClients = {{
    {"alexey_gromov", "Алексей Громов", "+375291234501", "gromov@mail.by", "Громов и Ко", 5.0},
    {"ekaterina_l", "Екатерина Лебедева", "+375291234502", "lebedeva@mail.by", "Katya L.", 0.0},
    {"maxim_zakharov", "Максим Захаров", "+375291234503", "zakharov@mail.by", "Zakh", 15.0},
    {"polina_novikova", "Полина Новикова", "+375291234504", "novikova@mail.by", "Polly Beats", 0.0},
    {"artem_kuznetsov", "Артём Кузнецов", "+375291234505", "kuznetsov@mail.by", "Kuzya", 10.0},
    {"olga_mironova", "Ольга Миронова", "+375291234506", "mironova@mail.by", "Mironova Trio", 20.0},
    {"nikita_belov", "Никита Белов", "+375291234507", "belov@mail.by", "Belov", 0.0},
    {"victoria_morozova", "Виктория Морозова", "+375291234508", "morozova@mail.by", "Vika M", 5.0},
    {"timur_akhmedov", "Тимур Ахмедов", "+375291234509", "akhmedov@mail.by", "Timur A.", 0.0},
    {"angelina_k", "Ангелина Королёва", "+375291234510", "koroleva@mail.by", "Angel", 0.0},
}};

const std::array<EngineerSeed, 4> kEngineers = {{
    {"daria_romanova", "Дарья Романова", "+375291000011", "romanova@studio.by",
     SkillSet{Skill::MIXING, Skill::LYRICS}, 30.0, 6, 35.0},
    {"pavel_tkachev", "Павел Ткачёв", "+375291000012", "tkachev@studio.by",
     SkillSet{Skill::RECORDING, Skill::BEATS}, 28.0, 9, 30.0},
    {"elena_savina", "Елена Савина", "+375291000013", "savina@studio.by",
     SkillSet{Skill::RECORDING, Skill::MIXING}, 32.0, 11, 40.0},
    {"igor_lavrov", "Игорь Лавров", "+375291000014", "lavrov@studio.by",
     SkillSet{Skill::RECORDING, Skill::MIXING, Skill::LYRICS, Skill::BEATS}, 38.0, 15, 45.0},
}};

// Прошлое: оплачены заранее, сеансы уже прошли. Будущее: подтверждённые сеансы на ближайшие две недели.
const std::array<OrderSeed, 41> kOrders = {{
    // ----- прошедшие записи и аренда -----
    {0, Kind::RECORDING, -27, 10, 3.0, 0, false, true, "Ночной город", "рок", 0, 0},
    {1, Kind::RECORDING, -26, 14, 2.0, 1, false, false, "Весна", "поп", 0, 0},
    {2, Kind::RECORDING, -24, 12, 4.0, 0, true, true, "Высота", "хип-хоп", 0, 0},
    {3, Kind::RENTAL, -23, 16, 3.0, 1, false, false, "", "", 0, 0},
    {4, Kind::RECORDING, -21, 11, 2.0, 2, false, false, "Дорога домой", "инди", 0, 0},
    {5, Kind::RECORDING, -20, 15, 3.0, 0, false, true, "Старый друг", "джаз", 0, 0},
    {6, Kind::RENTAL, -18, 13, 2.0, 2, false, false, "", "", 0, 0},
    {7, Kind::RECORDING, -17, 10, 2.5, 1, true, false, "Огни", "поп", 0, 0},
    {8, Kind::RECORDING, -15, 17, 2.0, 0, false, false, "Лето в городе", "электроника", 0, 0},
    {9, Kind::RENTAL, -14, 12, 4.0, 1, false, false, "", "", 0, 0},
    {0, Kind::RECORDING, -12, 14, 3.0, 2, false, true, "Эхо", "рок", 0, 0},
    {2, Kind::RECORDING, -10, 11, 2.0, 0, true, false, "Рубеж", "хип-хоп", 0, 0},
    {5, Kind::RENTAL, -8, 18, 2.0, 0, false, false, "", "", 0, 0},
    {3, Kind::RECORDING, -6, 13, 2.0, 1, false, false, "Бит сердца", "поп", 0, 0},
    {1, Kind::RECORDING, -4, 16, 3.0, 2, false, true, "Первый снег", "инди", 0, 0},
    {6, Kind::RECORDING, -2, 10, 2.0, 0, false, false, "Горизонт", "рок", 0, 0},
    // ----- будущие сеансы -----
    {4, Kind::RECORDING, 1, 12, 2.0, 0, false, true, "Новый день", "поп", 0, 0},
    {7, Kind::RECORDING, 1, 15, 3.0, 1, true, false, "Танцуй", "электроника", 0, 0},
    {8, Kind::RENTAL, 2, 11, 3.0, 2, false, false, "", "", 0, 0},
    {9, Kind::RECORDING, 2, 14, 2.0, 0, false, false, "Тишина", "инди", 0, 0},
    {0, Kind::RECORDING, 3, 10, 4.0, 1, false, true, "Маяк", "рок", 0, 0},
    {2, Kind::RECORDING, 3, 16, 2.0, 2, true, false, "Адреналин", "хип-хоп", 0, 0},
    {5, Kind::RENTAL, 4, 12, 3.0, 1, false, false, "", "", 0, 0},
    {1, Kind::RECORDING, 5, 13, 2.0, 0, false, false, "Ветер перемен", "поп", 0, 0},
    {3, Kind::RECORDING, 6, 11, 3.0, 2, false, true, "Звёзды", "электроника", 0, 0},
    {6, Kind::RECORDING, 7, 17, 2.0, 1, false, false, "Мосты", "рок", 0, 0},
    {7, Kind::RENTAL, 8, 10, 2.0, 0, false, false, "", "", 0, 0},
    {4, Kind::RECORDING, 9, 14, 2.5, 2, false, false, "Береги меня", "поп", 0, 0},
    {8, Kind::RECORDING, 10, 12, 3.0, 0, true, true, "Прилив", "хип-хоп", 0, 0},
    {9, Kind::RECORDING, 12, 15, 2.0, 1, false, false, "Утро", "инди", 0, 0},
    {0, Kind::RENTAL, 14, 11, 4.0, 2, false, false, "", "", 0, 0},
    // ----- задания без слота: тексты, биты, треки под ключ -----
    {1, Kind::LYRICS, -19, 0, 0, 0, false, false, "Весна", "поп", 1, 3},
    {2, Kind::BEAT, -16, 0, 0, 0, false, false, "Высота", "хип-хоп", 1, 3},
    {4, Kind::LYRICS, -9, 0, 0, 0, false, false, "Дорога домой", "инди", 0, 3},
    {5, Kind::TURNKEY, -7, 0, 0, 0, false, false, "Старый друг", "джаз", 1, 2},
    {8, Kind::BEAT, -5, 0, 0, 0, false, false, "Лето в городе", "электроника", 2, 2},
    {3, Kind::LYRICS, -3, 0, 0, 0, false, false, "Бит сердца", "поп", 2, 1},
    {7, Kind::BEAT, -2, 0, 0, 0, false, false, "Огни", "поп", 0, 1},
    {9, Kind::LYRICS, -1, 0, 0, 0, false, false, "Тишина", "инди", 0, 0},
    {6, Kind::TURNKEY, -1, 0, 0, 0, false, false, "Горизонт", "рок", 2, 0},
    {0, Kind::BEAT, 0, 0, 0, 0, false, false, "Маяк", "рок", 1, 0},
}};

}  // namespace

namespace {

// Общее состояние заполнения: база дат, залы, созданные люди.
struct SeedContext {
    Studio& st;
    DateTime today;
    std::vector<int> rooms;
    std::vector<int> clientIds;
    std::vector<int> engineerIds;
    int producerId = 0;

    DateTime at(int day, int hour, int minute = 0) const {
        return DateTime::fromMinutes(today.toMinutes() + static_cast<long long>(day) * 24 * 60 + hour * 60 + minute);
    }
};

struct ServiceIds {
    int recording = 0;
    int rental = 0;
    int lyrics = 0;
    int beat = 0;
    int turnkey = 0;
};

bool isSlotKind(Kind k) {
    return k == Kind::RECORDING || k == Kind::RENTAL;
}

void addRooms(SeedContext& c) {
    Studio& st = c.st;
    for (const auto& r : st.queries().rooms()) c.rooms.push_back(r.getId());
    while (c.rooms.size() < 2) {
        const bool first = c.rooms.empty();
        c.rooms.push_back(st.people().registerRoom(StudioRoom(0, first ? "Зал A" : "Зал B", first ? 70.0 : 50.0, first ? 60.0 : 40.0)));
    }
    c.rooms.resize(2);
    c.rooms.push_back(st.people().registerRoom(StudioRoom(0, "Зал C", 60.0, 45.0)));
}

// Оборудование: зал C, дополнение залов A и B и склад запасных позиций.
void addEquipment(SeedContext& c) {
    Studio& st = c.st;
    const auto equip = [&st](const char* model, EquipmentType type, double fee, bool critical) {
        return st.people().registerEquipment(Equipment(0, model, type, fee, critical, true));
    };
    const int roomC = c.rooms[2];
    st.people().installEquipment(roomC, equip("Neumann TLM 103", EquipmentType::MIC, 15.0, false));
    st.people().installEquipment(roomC, equip("Audient iD44", EquipmentType::CONSOLE, 0.0, true));
    st.people().installEquipment(roomC, equip("Yamaha HS8", EquipmentType::MONITOR, 0.0, true));
    st.people().installEquipment(roomC, equip("Gibson Les Paul", EquipmentType::INSTRUMENT, 12.0, false));
    st.people().installEquipment(roomC, equip("Roland TD-17 (ударные)", EquipmentType::INSTRUMENT, 15.0, false));
    st.people().installEquipment(c.rooms[0], equip("Audio-Technica AT4050", EquipmentType::MIC, 12.0, false));
    st.people().installEquipment(c.rooms[1], equip("Fender Stratocaster", EquipmentType::INSTRUMENT, 10.0, false));
    equip("AKG C414 (резерв)", EquipmentType::MIC, 12.0, false);
    equip("Ibanez RG (резерв)", EquipmentType::INSTRUMENT, 10.0, false);
    equip("Focusrite Scarlett 18i20 (резерв)", EquipmentType::CONSOLE, 0.0, true);
    equip("Adam A7X (резерв)", EquipmentType::MONITOR, 0.0, true);
}

void addPeople(SeedContext& c, ExtendedSeedResult& res) {
    Studio& st = c.st;
    for (const ClientSeed& s : kClients) {
        c.clientIds.push_back(st.people().registerClient(Client(0, s.name, s.phone, s.email, s.band, s.discount)));
        ++res.clients;
    }
    for (const EngineerSeed& e : kEngineers) {
        c.engineerIds.push_back(st.people().registerEngineer(SoundEngineer(0, e.name, e.phone, e.email, e.skills, EngineerRates{e.rate, e.percent}, e.years)));
        ++res.engineers;
    }
    st.people().registerProducer(Producer(0, "Артур Беляев", "+375291000021", "belyaev@studio.by", "хип-хоп", 25.0));
    st.people().registerProducer(Producer(0, "Лилия Орлова", "+375291000022", "orlova@studio.by", "поп", 22.0));
    st.people().registerProducer(Producer(0, "Станислав Рэй", "+375291000023", "rey@studio.by", "электроника", 28.0));
    res.producers = 3;
    const auto firstProducer = st.queries().producers().begin();
    if (firstProducer != st.queries().producers().end()) c.producerId = firstProducer->getId();
}

void addAccounts(const SeedContext& c) {
    const auto addUser = [&c](const std::string& login, Role role, int personId) {
        const std::string salt = PasswordHasher::generateSalt();
        c.st.people().registerUser(User(0, login, salt, PasswordHasher::hash(kDemoAccountSecret, salt), role, personId));
    };
    for (std::size_t i = 0; i < c.clientIds.size(); ++i) addUser(kClients[i].login, Role::CLIENT, c.clientIds[i]);
    for (std::size_t i = 0; i < c.engineerIds.size(); ++i) addUser(kEngineers[i].login, Role::ENGINEER, c.engineerIds[i]);
}

int serviceIdByName(const Studio& st, std::string_view name) {
    for (const auto& s : st.catalog().services())
        if (s->getName() == name) return s->getId();
    return 0;
}

int tariffIdByIndex(const Studio& st, int serviceId, int index) {
    const auto& list = st.catalog().services().get(serviceId)->tariffs();
    return list.empty() ? 0 : list[static_cast<std::size_t>(index) % list.size()].id;
}

// Первое исправное оборудование зала с платой за аренду (или 0)
int firstRentableEquipment(const Studio& st, int roomId) {
    for (int eqId : st.queries().rooms().get(roomId).equipmentIds()) {
        const Equipment& eq = st.queries().equipment().get(eqId);
        if (eq.getRentalFee() > 0.0 && eq.isWorking()) return eqId;
    }
    return 0;
}

NewOrderItem buildSlotItem(const SeedContext& c, const ServiceIds& ids, const OrderSeed& o) {
    NewOrderItem n;
    n.details[DetailKey::kGenre] = o.genre;
    n.serviceId = o.kind == Kind::RECORDING ? ids.recording : ids.rental;
    n.params.roomId = c.rooms[static_cast<std::size_t>(o.room)];
    n.params.hours = o.hours;
    n.slotStart = c.at(o.day, o.hour);
    if (o.kind == Kind::RECORDING) {
        n.details[DetailKey::kTrackTitle] = o.title;
        if (o.producer) n.params.producerId = c.producerId;
    }
    if (o.rent) {
        const int eqId = firstRentableEquipment(c.st, n.params.roomId);
        if (eqId != 0) n.params.rentedEquipmentIds.push_back(eqId);
    }
    return n;
}

NewOrderItem buildBriefItem(const SeedContext& c, const ServiceIds& ids, const OrderSeed& o) {
    NewOrderItem n;
    n.details[DetailKey::kGenre] = o.genre;
    if (o.kind == Kind::LYRICS) n.serviceId = ids.lyrics;
    else if (o.kind == Kind::BEAT) n.serviceId = ids.beat;
    else n.serviceId = ids.turnkey;
    n.params.tariffId = tariffIdByIndex(c.st, n.serviceId, o.tariff);
    n.details[DetailKey::kMood] = "по брифу клиента";
    n.details[DetailKey::kComment] = std::string("Проект «") + o.title + "»";
    return n;
}

// Продвигает оплаченное задание без слота: назначение, начало работы, завершение
void progressBriefItem(const SeedContext& c, int itemId, const OrderSeed& o) {
    const Skill need = o.kind == Kind::LYRICS ? Skill::LYRICS : Skill::BEATS;
    std::vector<int> candidates;
    for (int id : c.engineerIds)
        if (c.st.queries().engineers().get(id).getSkills().has(need)) candidates.push_back(id);
    if (candidates.empty()) return;
    const int chosen = candidates[static_cast<std::size_t>(o.client + o.tariff) % candidates.size()];
    OrderItem& item = c.st.orderOps().orderItemMutable(itemId);
    if (o.progress >= 1) item.assignExecutor(chosen);
    if (o.progress >= 2) item.start();
    if (o.progress >= 3) item.finish(c.at(o.day + 2, 18));
}

// Оформляет и оплачивает один заказ от имени клиента через настоящий сервис оформления
void placeOrder(const SeedContext& c, const ServiceIds& ids, AuthService& auth, CheckoutService& checkout,
                IPaymentGateway& gateway, const OrderSeed& o) {
    const bool slot = isSlotKind(o.kind);
    DateTime when = c.at(o.day, 9);
    if (slot) when = o.day < 0 ? c.at(o.day - 3, 9) : c.at(0, 8);
    c.st.activity().noteTime(when);
    auth.logout();
    auth.login(kClients[o.client].login, kDemoAccountSecret, when);
    const NewOrderItem item = slot ? buildSlotItem(c, ids, o) : buildBriefItem(c, ids, o);
    PaymentDetails card{"4111111111111111", "DEMO CLIENT", "12/30", "123"};
    const int itemId = checkout.addItem(item, when);
    checkout.checkout({itemId}, gateway, card, when);
    if (!slot) progressBriefItem(c, itemId, o);
}

void placeAllOrders(const SeedContext& c, const std::filesystem::path& mediaDir, ExtendedSeedResult& res) {
    ServiceIds ids;
    ids.recording = serviceIdByName(c.st, "Запись трека");
    ids.rental = serviceIdByName(c.st, "Аренда студии");
    ids.lyrics = serviceIdByName(c.st, "Написание текста");
    ids.beat = serviceIdByName(c.st, "Написание бита");
    ids.turnkey = serviceIdByName(c.st, "Трек под ключ");

    AuthService auth(c.st);
    CheckoutService checkout(c.st, auth, mediaDir);
    MockPaymentGateway gateway;
    for (const OrderSeed& o : kOrders) {
        try {
            placeOrder(c, ids, auth, checkout, gateway, o);
            ++res.orders;
        }
        catch (const StudioException&) {
            ++res.skipped;
        }
    }
    auth.logout();
}

// Статусы проектов по прошедшим записям: часть уже на сведении
void advanceDemoProjects(Studio& st) {
    int step = 0;
    for (const auto& p : st.queries().projects()) {
        using enum ProjectStatus;
        if (p.getTitle() == "Первый альбом" || p.getTitle() == "Сингл «Лето»") continue;
        const ProjectStatus target = (step % 3 == 0) ? MIXING : RECORDING;
        ++step;
        try {
            if (p.getStatus() < RECORDING) st.people().advanceProject(p.getId(), RECORDING);
            if (target == MIXING && p.getStatus() < MIXING) st.people().advanceProject(p.getId(), MIXING);
        }
        catch (const StudioException&) {
            std::fputs("core/src/DemoDataExtended.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
            // проект уже на нужном или более позднем этапе
        }
    }
}

}  // namespace

ExtendedSeedResult seedExtendedDemo(Studio& st, const std::filesystem::path& mediaDir) {
    ExtendedSeedResult res;
    if (const auto already = st.queries().clients().findIf([](const Client& c) { return c.getEmail() == kClients[0].email; }); already != nullptr) return res;

    const std::string previousActor = st.activity().actor();
    st.activity().setActor("демо-данные");

    SeedContext ctx{st, st.activity().currentTime().dayStart(), {}, {}, {}, 0};
    if (ctx.today.year() < 2024) ctx.today = DateTime(2026, 12, 15, 0, 0);
    st.activity().noteTime(ctx.at(-30, 8));

    addRooms(ctx);
    addEquipment(ctx);
    addPeople(ctx, res);
    addAccounts(ctx);
    placeAllOrders(ctx, mediaDir, res);
    advanceDemoProjects(st);

    st.activity().setActor(previousActor);
    res.added = true;
    return res;
}
