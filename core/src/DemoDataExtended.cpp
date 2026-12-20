#include "DemoData.h"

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

const ClientSeed kClients[] = {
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
};

const EngineerSeed kEngineers[] = {
    {"daria_romanova", "Дарья Романова", "+375291000011", "romanova@studio.by",
     SkillSet{Skill::MIXING, Skill::LYRICS}, 30.0, 6, 35.0},
    {"pavel_tkachev", "Павел Ткачёв", "+375291000012", "tkachev@studio.by",
     SkillSet{Skill::RECORDING, Skill::BEATS}, 28.0, 9, 30.0},
    {"elena_savina", "Елена Савина", "+375291000013", "savina@studio.by",
     SkillSet{Skill::RECORDING, Skill::MIXING}, 32.0, 11, 40.0},
    {"igor_lavrov", "Игорь Лавров", "+375291000014", "lavrov@studio.by",
     SkillSet{Skill::RECORDING, Skill::MIXING, Skill::LYRICS, Skill::BEATS}, 38.0, 15, 45.0},
};

// Прошлое: оплачены заранее, сеансы уже прошли. Будущее: подтверждённые сеансы на ближайшие две недели.
const OrderSeed kOrders[] = {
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
};

}  // namespace

ExtendedSeedResult seedExtendedDemo(Studio& st, const std::filesystem::path& mediaDir) {
    ExtendedSeedResult res;
    const auto already = st.clients().findIf([](const Client& c) { return c.getEmail() == kClients[0].email; });
    if (already != nullptr) return res;

    const std::string previousActor = st.actor();
    st.setActor("демо-данные");

    // ----- база дат -----
    DateTime today = st.currentTime().dayStart();
    if (today.year() < 2024) today = DateTime(2026, 12, 15, 0, 0);
    const auto at = [&today](int day, int hour, int minute = 0) {
        return DateTime::fromMinutes(today.toMinutes() + static_cast<long long>(day) * 24 * 60 + hour * 60 + minute);
    };
    st.noteTime(at(-30, 8));

    // ----- залы -----
    std::vector<int> rooms;
    for (const auto& r : st.rooms()) rooms.push_back(r.getId());
    while (rooms.size() < 2) {
        rooms.push_back(st.registerRoom(StudioRoom(0, rooms.empty() ? "Зал A" : "Зал B", rooms.empty() ? 70.0 : 50.0,
                                                    rooms.empty() ? 60.0 : 40.0)));
    }
    const int roomC = st.registerRoom(StudioRoom(0, "Зал C", 60.0, 45.0));
    rooms.resize(2);
    rooms.push_back(roomC);

    // ----- оборудование: зал C, дополнение зала A и склад запасных -----
    const auto equip = [&st](const char* model, EquipmentType type, double fee, bool critical) {
        return st.registerEquipment(Equipment(0, model, type, fee, critical, true));
    };
    st.installEquipment(roomC, equip("Neumann TLM 103", EquipmentType::MIC, 15.0, false));
    st.installEquipment(roomC, equip("Audient iD44", EquipmentType::CONSOLE, 0.0, true));
    st.installEquipment(roomC, equip("Yamaha HS8", EquipmentType::MONITOR, 0.0, true));
    st.installEquipment(roomC, equip("Gibson Les Paul", EquipmentType::INSTRUMENT, 12.0, false));
    st.installEquipment(roomC, equip("Roland TD-17 (ударные)", EquipmentType::INSTRUMENT, 15.0, false));
    st.installEquipment(rooms[0], equip("Audio-Technica AT4050", EquipmentType::MIC, 12.0, false));
    st.installEquipment(rooms[1], equip("Fender Stratocaster", EquipmentType::INSTRUMENT, 10.0, false));
    equip("AKG C414 (резерв)", EquipmentType::MIC, 12.0, false);
    equip("Ibanez RG (резерв)", EquipmentType::INSTRUMENT, 10.0, false);
    equip("Focusrite Scarlett 18i20 (резерв)", EquipmentType::CONSOLE, 0.0, true);
    equip("Adam A7X (резерв)", EquipmentType::MONITOR, 0.0, true);

    // ----- люди -----
    std::vector<int> clientIds, engineerIds;
    for (const ClientSeed& c : kClients) {
        clientIds.push_back(st.registerClient(Client(0, c.name, c.phone, c.email, c.band, c.discount)));
        ++res.clients;
    }
    for (const EngineerSeed& e : kEngineers) {
        engineerIds.push_back(st.registerEngineer(SoundEngineer(0, e.name, e.phone, e.email, e.skills, e.rate, e.years, e.percent)));
        ++res.engineers;
    }
    st.registerProducer(Producer(0, "Артур Беляев", "+375291000021", "belyaev@studio.by", "хип-хоп", 25.0));
    st.registerProducer(Producer(0, "Лилия Орлова", "+375291000022", "orlova@studio.by", "поп", 22.0));
    st.registerProducer(Producer(0, "Станислав Рэй", "+375291000023", "rey@studio.by", "электроника", 28.0));
    res.producers = 3;
    int producerId = 0;
    const auto firstProducer = st.producers().begin();
    if (firstProducer != st.producers().end()) producerId = firstProducer->getId();

    // ----- учётные записи -----
    const auto addUser = [&st](const std::string& login, Role role, int personId) {
        const std::string salt = PasswordHasher::generateSalt();
        st.registerUser(User(0, login, salt, PasswordHasher::hash(kDemoPassword, salt), role, personId));
    };
    for (std::size_t i = 0; i < clientIds.size(); ++i) addUser(kClients[i].login, Role::CLIENT, clientIds[i]);
    for (std::size_t i = 0; i < engineerIds.size(); ++i) addUser(kEngineers[i].login, Role::ENGINEER, engineerIds[i]);

    // ----- заказы: через настоящий сервис оформления, как у клиента -----
    const auto serviceId = [&st](const std::string& name) {
        for (const auto& s : st.services())
            if (s->getName() == name) return s->getId();
        return 0;
    };
    const auto tariffId = [&st](int svc, int index) {
        const auto& list = st.services().get(svc)->tariffs();
        return list.empty() ? 0 : list[static_cast<std::size_t>(index) % list.size()].id;
    };
    const int svcRecording = serviceId("Запись трека");
    const int svcRental = serviceId("Аренда студии");
    const int svcLyrics = serviceId("Написание текста");
    const int svcBeat = serviceId("Написание бита");
    const int svcTurnkey = serviceId("Трек под ключ");

    AuthService auth(st);
    CheckoutService checkout(st, auth, mediaDir);
    MockPaymentGateway gateway;

    for (const OrderSeed& o : kOrders) {
        const bool slot = o.kind == Kind::RECORDING || o.kind == Kind::RENTAL;
        const DateTime when = slot ? (o.day < 0 ? at(o.day - 3, 9) : at(0, 8)) : at(o.day, 9);
        try {
            st.noteTime(when);
            auth.logout();
            auth.login(kClients[o.client].login, kDemoPassword, when);
            NewOrderItem n;
            n.details[DetailKey::kGenre] = o.genre;
            if (slot) {
                n.serviceId = o.kind == Kind::RECORDING ? svcRecording : svcRental;
                n.params.roomId = rooms[static_cast<std::size_t>(o.room)];
                n.params.hours = o.hours;
                n.slotStart = at(o.day, o.hour);
                if (o.kind == Kind::RECORDING) {
                    n.details[DetailKey::kTrackTitle] = o.title;
                    if (o.producer) n.params.producerId = producerId;
                }
                if (o.rent) {
                    for (int eqId : st.rooms().get(n.params.roomId).equipmentIds()) {
                        const Equipment& eq = st.equipment().get(eqId);
                        if (eq.getRentalFee() > 0.0 && eq.isWorking()) {
                            n.params.rentedEquipmentIds.push_back(eqId);
                            break;
                        }
                    }
                }
            }
            else {
                n.serviceId = o.kind == Kind::LYRICS ? svcLyrics : (o.kind == Kind::BEAT ? svcBeat : svcTurnkey);
                n.params.tariffId = tariffId(n.serviceId, o.tariff);
                n.details[DetailKey::kMood] = "по брифу клиента";
                n.details[DetailKey::kComment] = std::string("Проект «") + o.title + "»";
            }
            PaymentDetails card{"4111111111111111", "DEMO CLIENT", "12/30", "123"};
            const int itemId = checkout.addItem(n, when);
            const CheckoutResult paid = checkout.checkout({itemId}, gateway, card, when);
            ++res.orders;

            if (!slot) {
                OrderItem& item = st.orderItemMutable(itemId);
                const Skill need = o.kind == Kind::LYRICS ? Skill::LYRICS : Skill::BEATS;
                std::vector<int> candidates;
                for (int id : engineerIds)
                    if (st.engineers().get(id).getSkills().has(need)) candidates.push_back(id);
                const int chosen =
                    candidates.empty() ? 0 : candidates[static_cast<std::size_t>(o.client + o.tariff) % candidates.size()];
                if (o.progress >= 1 && chosen != 0) item.assignExecutor(chosen);
                if (o.progress >= 2 && chosen != 0) item.start();
                if (o.progress >= 3 && chosen != 0) item.finish(at(o.day + 2, 18));
            }
            (void)paid;
        }
        catch (const StudioException&) {
            ++res.skipped;
        }
    }
    auth.logout();

    // Статусы проектов по прошедшим записям: часть уже на сведении или мастеринге
    int step = 0;
    for (const auto& p : st.projects()) {
        if (p.getTitle() == "Первый альбом" || p.getTitle() == "Сингл «Лето»") continue;
        try {
            const ProjectStatus target = (step % 3 == 0) ? ProjectStatus::MIXING : ProjectStatus::RECORDING;
            if (p.getStatus() < target) {
                if (p.getStatus() < ProjectStatus::RECORDING) st.advanceProject(p.getId(), ProjectStatus::RECORDING);
                if (target == ProjectStatus::MIXING) st.advanceProject(p.getId(), ProjectStatus::MIXING);
            }
        }
        catch (const StudioException&) {
        }
        ++step;
    }

    st.setActor(previousActor);
    res.added = true;
    return res;
}
