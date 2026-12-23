#include "DemoData.h"

#include "PasswordHasher.h"
#include "ServiceCatalog.h"

namespace {

// Каталог из 7 услуг (прайс из паспорта проекта, раздел 4). roomBId — зал для слота «Песни в подарок».
void seedDemoCatalog(Studio& st, int roomBId) {
    auto details = [](std::string name, std::string shortText, std::string fullText, std::string imageKey, int order,
                      SkillSet skills) {
        ServiceDetails d;
        d.name = std::move(name);
        d.shortDescription = std::move(shortText);
        d.fullDescription = std::move(fullText);
        d.imageKey = std::move(imageKey);
        d.sortOrder = order;
        d.requiredSkills = skills;
        return d;
    };
    auto add = [&st](std::unique_ptr<Service> s, const std::vector<Tariff>& tariffs) {
        const int id = st.catalog().addService(std::move(s));
        Service& svc = *st.catalog().servicesMutable().get(id);
        for (const Tariff& t : tariffs) svc.addTariff(t);
        svc.setActive(true);
        return id;
    };
    auto tariff = [](std::string name, double price, std::string note = "", double slotHours = 0.0, int slotRoom = 0) {
        Tariff t;
        t.name = std::move(name);
        t.price = price;
        t.note = std::move(note);
        t.slotHours = slotHours;
        t.slotRoomId = slotRoom;
        return t;
    };

    {
        const ServiceDetails d = details("Запись трека", "Запись вокала и инструментов со звукорежиссёром",
                                         "Часы работы в зале со звукорежиссёром. Можно добавить продюсера.", "recording",
                                         1, SkillSet{Skill::RECORDING});
        add(std::make_unique<HourlyService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, HourlyMode::RECORDING, d.requiredSkills), {});
    }
    {
        const ServiceDetails d = details("Аренда студии", "Зал без работника", "Аренда зала на нужное время без звукорежиссёра.",
                                         "rental", 2, SkillSet{});
        add(std::make_unique<HourlyService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, HourlyMode::RENTAL, d.requiredSkills), {});
    }
    {
        const ServiceDetails d = details("Сведение и мастеринг", "Сведение и мастеринг ваших треков, онлайн или в студии",
                                         "Цена за трек. Онлайн: загрузите файлы, работа попадает в очередь. В студии: слот 2 часа на трек.",
                                         "mixing", 3, SkillSet{Skill::MIXING});
        add(std::make_unique<PerTrackService>(0, d.name, d.shortDescription, d.fullDescription, d.imageKey,
                                              d.requiredSkills, d.sortOrder),
            {tariff("Вокал + готовый минус", 100.0), tariff("Мультитрек", 150.0)});
    }
    {
        const ServiceDetails d = details("Написание текста", "Текст песни под ваш замысел", "Опишите тему и настроение в брифе.",
                                         "lyrics", 4, SkillSet{Skill::LYRICS});
        add(std::make_unique<FixedTariffService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, WizardTemplate::BRIEF, d.requiredSkills),
            {tariff("Простой", 150.0), tariff("Под готовую мелодию с подгонкой ритмики", 250.0),
             tariff("Сложный жанр", 350.0)});
    }
    {
        const ServiceDetails d = details("Написание бита", "Бит и аранжировка", "Опишите жанр и референсы в брифе.", "beats", 5,
                                         SkillSet{Skill::BEATS});
        add(std::make_unique<FixedTariffService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, WizardTemplate::BRIEF, d.requiredSkills),
            {tariff("Простой", 250.0), tariff("Расширенная аранжировка", 450.0),
             tariff("Премиум, живые инструменты", 800.0)});
    }
    {
        const ServiceDetails d = details("Трек под ключ", "От идеи до готового трека", "Выберите набор работ по тарифу и опишите задачу.",
                                         "turnkey", 6, SkillSet{});
        add(std::make_unique<FixedTariffService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, WizardTemplate::BRIEF, d.requiredSkills),
            {tariff("Песня в подарок", 200.0, "2 часа записи в зале B под готовый минус и сведение", 2.0, roomBId),
             tariff("Стандарт", 1500.0, "Текст, аранжировка, запись, тюнинг, сведение, мастеринг"),
             tariff("Расширенный", 2200.0), tariff("Премиум", 3000.0)});
    }
    {
        const ServiceDetails d = details("Дистрибуция", "Выпуск релиза на стриминговые площадки",
                                         "Spotify, Apple Music, Яндекс Музыка, VK и другие. Права сохраняются за вами.",
                                         "distribution", 7, SkillSet{});
        add(std::make_unique<FixedTariffService>(ServicePosition{0, d.sortOrder}, d.name, d.shortDescription, d.fullDescription, d.imageKey, WizardTemplate::RELEASE, d.requiredSkills),
            {tariff("Сингл", 80.0), tariff("EP или альбом", 250.0)});
    }
}

}  // namespace

void seedDemoData(Studio& st) {
    using enum EquipmentType;
    st.activity().setActor("демо-данные");
    st.activity().noteTime(DateTime(2026, 12, 1, 8, 0));
    const int c1 = st.people().registerClient(Client(0, "Иван Петров", "+375291112233", "ivan@mail.by", "Северный ветер", 10));
    const int c2 = st.people().registerClient(Client(0, "Анна Соколова", "+375334445566", "anna@mail.by", "Anna S.", 0));
    st.people().registerClient(Client(0, "Дмитрий Орлов", "+375447778899", "orlov@mail.by", "Orlov Band", 25));

    const int e1 = st.people().registerEngineer(SoundEngineer(0, "Сергей Волков", "+375291000001", "volkov@studio.by", SkillSet{Skill::RECORDING, Skill::LYRICS, Skill::BEATS}, EngineerRates{25.0, SoundEngineer::kDefaultPerTrackPercent}, 8));
    st.people().registerEngineer(SoundEngineer(0, "Мария Ким", "+375291000002", "kim@studio.by", SkillSet{Skill::MIXING, Skill::BEATS}, EngineerRates{35.0, SoundEngineer::kDefaultPerTrackPercent}, 12));
    const int p1 = st.people().registerProducer(Producer(0, "Олег Лис", "+375291000003", "lis@studio.by", "рок", 20.0));

    const int mic = st.people().registerEquipment(Equipment(0, "Neumann U87", MIC, 15.0, false));
    const int cons = st.people().registerEquipment(Equipment(0, "SSL Nucleus", CONSOLE, 0.0, true));
    const int mon = st.people().registerEquipment(Equipment(0, "Genelec 8040", MONITOR, 0.0, true));
    const int gtr = st.people().registerEquipment(Equipment(0, "Fender Telecaster", INSTRUMENT, 10.0, false));
    const int mic2 = st.people().registerEquipment(Equipment(0, "Shure SM7B", MIC, 0.0, false));
    // Запасное оборудование (склад): не установлено ни в одном зале.
    st.people().registerEquipment(Equipment(0, "Rode NT1 (резерв)", MIC, 10.0, false));
    st.people().registerEquipment(Equipment(0, "Behringer X32 (резерв)", CONSOLE, 0.0, true));
    st.people().registerEquipment(Equipment(0, "Genelec 8030 (резерв)", MONITOR, 0.0, true));
    st.people().registerEquipment(Equipment(0, "Yamaha P-45 (резерв)", INSTRUMENT, 10.0, false));

    const int r1 = st.people().registerRoom(StudioRoom(0, "Зал A", 70.0, 60.0));
    const int r2 = st.people().registerRoom(StudioRoom(0, "Зал B", 50.0, 40.0));
    st.people().installEquipment(r1, mic);
    st.people().installEquipment(r1, cons);
    st.people().installEquipment(r1, gtr);
    st.people().installEquipment(r2, mon);
    st.people().installEquipment(r2, mic2);

    const int pr1 = st.people().createProject(Project(0, c1, "Первый альбом", "рок"));
    st.people().createProject(Project(0, c2, "Сингл «Лето»", "поп"));
    st.people().advanceProject(pr1, ProjectStatus::RECORDING);

    SessionData d;
    d.clientId = c1; d.engineerId = e1; d.roomId = r1; d.projectId = pr1; d.producerId = p1;
    d.start = DateTime(2026, 12, 1, 10, 0);
    d.durationHours = 4;
    d.rentedEquipmentIds = {mic, gtr};
    const int s1 = st.schedule().planSession(SessionType::RECORDING, d, 6);
    st.schedule().confirmSession(s1);
    st.schedule().issueInvoice(s1);

    seedDemoCatalog(st, r2);
    st.activity().setActor("система");
}

void seedDemoAccounts(Studio& st) {
    const auto addUser = [&st](const std::string& login, Role role, int personId) {
        const std::string salt = PasswordHasher::generateSalt();
        st.people().registerUser(User(0, login, salt, PasswordHasher::hash(kDemoAccountSecret, salt), role, personId));
    };
    const auto clientByName = [&st](const std::string& name) {
        const Client* c = st.queries().clients().findIf([&name](const Client& x) { return x.getName() == name; });
        return c != nullptr ? c->getId() : 0;
    };
    const auto engineerByName = [&st](const std::string& name) {
        const SoundEngineer* e = st.queries().engineers().findIf([&name](const SoundEngineer& x) { return x.getName() == name; });
        return e != nullptr ? e->getId() : 0;
    };
    st.activity().setActor("демо-данные");
    if (const int id = clientByName("Иван Петров"); id != 0) addUser("ivan_petrov", Role::CLIENT, id);
    if (const int id = clientByName("Анна Соколова"); id != 0) addUser("anna_sokolova", Role::CLIENT, id);
    if (const int id = engineerByName("Сергей Волков"); id != 0) addUser("volkov", Role::ENGINEER, id);
    if (const int id = engineerByName("Мария Ким"); id != 0) addUser("maria_kim", Role::ENGINEER, id);
    st.activity().setActor("система");
}
