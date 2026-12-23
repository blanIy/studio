#include <string_view>
#include <format>
#include <cassert>
#include "TestAssertions.h"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#include "AuthService.h"
#include "DateTime.h"
#include "DemoData.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Service.h"
#include "ServiceCatalog.h"
#include "Storage.h"
#include "Studio.h"
#include "Utils.h"

namespace {

using testsupport::expectThrows;

using testsupport::near;

const DateTime kNow(2026, 12, 10, 9, 0);

Tariff makeTariff(std::string_view name, double price, double slotHours = 0.0, int slotRoom = 0) {
    Tariff t;
    t.name = name;
    t.price = price;
    t.slotHours = slotHours;
    t.slotRoomId = slotRoom;
    return t;
}

ServiceDetails makeDetails(std::string_view name) {
    ServiceDetails d;
    d.name = name;
    d.shortDescription = "Краткое описание";
    d.fullDescription = "Полное описание";
    d.imageKey = "key_1";
    d.sortOrder = 10;
    d.requiredSkills = SkillSet{Skill::RECORDING};
    return d;
}

const Service* findByName(const Studio& st, std::string_view name) {
    for (const auto& s : st.catalog().services())
        if (s->getName() == name) return s.get();
    return nullptr;
}

void testTariffValidation() {
    expectThrows<ValidationException>([] { makeTariff("", 10.0).validate(); });
    expectThrows<ValidationException>([] { makeTariff("Т", 0.0).validate(); });
    expectThrows<ValidationException>([] { makeTariff("Т", -5.0).validate(); });
    expectThrows<ValidationException>([] { makeTariff(std::string(61, 'a'), 5.0).validate(); });
    expectThrows<ValidationException>([] { makeTariff("Т", 5.0, 0.25).validate(); });
    expectThrows<ValidationException>([] { makeTariff("Т", 5.0, 13.0).validate(); });
    expectThrows<ValidationException>([] { makeTariff("Т", 5.0, 0.0, 3).validate(); });
    makeTariff("Т", 5.0, 2.0, 3).validate();
    Tariff t = makeTariff("Т | с разделителем", 12.5, 2.0, 1);
    t.note = "строка\nс переводом";
    t.id = 3;
    const auto fields = util::splitRecord(t.toRecord(7));
    int serviceId = 0;
    const Tariff back = Tariff::fromFields(std::vector<std::string>(fields.begin() + 1, fields.end()), serviceId);
    assert(serviceId == 7 && back.name == t.name && back.note == t.note && near(back.price, 12.5));
}

void testServiceFieldsAndModels() {
    expectThrows<ValidationException>([] { HourlyService(ServicePosition{0, 1}, "", "к", "п", "k", HourlyMode::RECORDING, SkillSet{}); });
    expectThrows<ValidationException>([] { HourlyService(ServicePosition{0, 1}, "Н", "", "п", "k", HourlyMode::RECORDING, SkillSet{}); });
    expectThrows<ValidationException>([] { HourlyService(ServicePosition{0, 1}, "Н", "к", "п", "путь/к файлу", HourlyMode::RECORDING, SkillSet{}); });
    expectThrows<ValidationException>([] { HourlyService(ServicePosition{0, -1}, "Н", "к", "п", "k", HourlyMode::RECORDING, SkillSet{}); });
    expectThrows<ValidationException>([] { HourlyService(ServicePosition{0, 1}, std::string(81, 'a'), "к", "п", "k", HourlyMode::RECORDING, SkillSet{}); });
    expectThrows<ValidationException>([] {
        FixedTariffService(ServicePosition{0, 1}, "Н", "к", "п", "k", WizardTemplate::SLOT, SkillSet{});
    });
    expectThrows<ValidationException>([] {
        FixedTariffService(ServicePosition{0, 1}, "Н", "к", "п", "k", WizardTemplate::PER_TRACK_ORDER, SkillSet{});
    });
    HourlyService hourly(ServicePosition{0, 1}, "Н", "к", "п", "k", HourlyMode::RECORDING, SkillSet{});
    expectThrows<ConstraintViolationException>([&hourly] { hourly.addTariff(makeTariff("Т", 10.0)); });
    assert(hourly.isComplete());

    FixedTariffService fixed(ServicePosition{0, 1}, "Ф", "к", "", "k", WizardTemplate::BRIEF, SkillSet{});
    assert(!fixed.isComplete() && !fixed.isSellable());
    expectThrows<ConstraintViolationException>([&fixed] { fixed.setActive(true); });
    const int t1 = fixed.addTariff(makeTariff("Первый", 100.0));
    const int t2 = fixed.addTariff(makeTariff("Второй", 200.0));
    assert(t1 == 1 && t2 == 2);
    expectThrows<ValidationException>([&fixed] { fixed.addTariff(makeTariff("первый", 50.0)); });  // регистр не важен
    fixed.setActive(true);
    assert(fixed.isSellable());
    Tariff upd = fixed.tariff(t2);
    upd.price = 250.0;
    fixed.updateTariff(upd);
    assert(near(fixed.tariff(t2).price, 250.0));
    upd.name = "Первый";
    expectThrows<ValidationException>([&fixed, &upd] { fixed.updateTariff(upd); });
    fixed.removeTariff(t1);
    expectThrows<ConstraintViolationException>([&fixed, &t2] { fixed.removeTariff(t2); });  // последний у активной
    expectThrows<NotFoundException>([&fixed] { fixed.removeTariff(99); });
    expectThrows<NotFoundException>([&fixed] { fixed.tariff(99); });
    fixed.setActive(false);
    fixed.removeTariff(t2);
    assert(fixed.tariffs().empty());
    const int t3 = fixed.addTariff(makeTariff("Третий", 5.0));
    assert(t3 == 1);  // id внутри услуги начинаются заново с max+1

    PerTrackService perTrack(0, "П", "к", "п", "k", SkillSet{}, 1);
    expectThrows<ValidationException>([&perTrack] { perTrack.addTariff(makeTariff("Т", 100.0, 2.0)); });  // слот только у «целиком»
    for (int i = 0; i < 12; ++i) perTrack.addTariff(makeTariff(std::format("Т{}", std::to_string(i)), 10.0 + i));
    expectThrows<ConstraintViolationException>([&perTrack] { perTrack.addTariff(makeTariff("Лишний", 1.0)); });
}

void testPricing() {
    Studio st;
    seedDemoData(st);
    const int roomA = 1;
    const int roomB = 2;  // Зал A 70/60, Зал B 50/40
    const int producer = 1;          // 20 BYN/ч
    const int client10 = 1;          // скидка 10%
    const int client0 = 2;           // без скидки
    const Service& rec = *findByName(st, "Запись трека");
    const Service& rent = *findByName(st, "Аренда студии");
    const Service& mix = *findByName(st, "Сведение и мастеринг");
    const Service& gift = *findByName(st, "Трек под ключ");

    ServiceParams p;
    p.roomId = roomB;
    p.hours = 2.0;
    assert(near(rec.price(p, st.catalog().pricingContext(client0, roomB, 0)), 100.0));
    p.producerId = producer;
    assert(near(rec.price(p, st.catalog().pricingContext(client0, roomB, producer)), 140.0));
    assert(near(rec.price(p, st.catalog().pricingContext(client10, roomB, producer)), 126.0));
    // Цена каталога совпадает с расчётом сессии (без аренды оборудования)
    assert(near(rec.price(p, st.catalog().pricingContext(client10, roomB, producer)),
                st.schedule().estimateCost(SessionType::RECORDING, 4, 2.0, CostParticipants{roomB, 1, client10, producer})));
    ServiceParams r;
    r.roomId = roomA;
    r.hours = 3.0;
    assert(near(rent.price(r, st.catalog().pricingContext(client0, roomA, 0)), 180.0));
    assert(near(rent.price(r, st.catalog().pricingContext(client10, roomA, 0)), 162.0));
    assert(near(rent.price(r, st.catalog().pricingContext(client10, roomA, 0)),
                st.schedule().estimateCost(SessionType::RENTAL, 1, 3.0, CostParticipants{roomA, 0, client10, 0})));
    assert(rent.slotType(r) == std::optional<SessionType>(SessionType::RENTAL) && near(rent.slotHours(r), 3.0));
    assert(rec.slotType(p) == std::optional<SessionType>(SessionType::RECORDING));
    // Невалидные параметры
    ServiceParams bad = p;
    bad.hours = 0.25;
    expectThrows<ValidationException>([&rec, &bad, &st] { rec.price(bad, st.catalog().pricingContext(0, roomB, 0)); });
    bad = p;
    bad.roomId = 0;
    expectThrows<ValidationException>([&rec, &bad] { rec.price(bad, PricingContext{}); });
    ServiceParams rentProducer = r;
    rentProducer.producerId = producer;
    expectThrows<ValidationException>([&rent, &rentProducer] { rent.price(rentProducer, PricingContext{}); });

    // За трек
    const int vocal = mix.tariffs()[0].id;
    const int multi = mix.tariffs()[1].id;
    ServiceParams m;
    m.tariffId = vocal;
    m.tracksCount = 3;
    m.online = true;
    assert(near(mix.price(m, st.catalog().pricingContext(client0, 0, 0)), 300.0));
    assert(mix.slotType(m) == std::nullopt && near(mix.slotHours(m), 0.0));
    m.tariffId = multi;
    assert(near(mix.price(m, st.catalog().pricingContext(client10, 0, 0)), 405.0));
    m.online = false;
    expectThrows<ValidationException>([&mix, &m] { mix.price(m, PricingContext{}); });  // не выбран зал
    m.roomId = roomA;
    assert(mix.slotType(m) == std::optional<SessionType>(SessionType::MIXING) && near(mix.slotHours(m), 6.0));
    assert(near(mix.price(m, st.catalog().pricingContext(client0, roomA, 0)), 450.0));
    m.tracksCount = 7;
    expectThrows<ValidationException>([&mix, &m] { mix.price(m, PricingContext{}); });
    m.tracksCount = 0;
    expectThrows<ValidationException>([&mix, &m] { mix.price(m, PricingContext{}); });
    m.tracksCount = 1;
    m.tariffId = 99;
    expectThrows<NotFoundException>([&mix, &m] { mix.price(m, PricingContext{}); });

    // Тариф целиком и слот в тарифе
    const Tariff& present = gift.tariffs()[0];
    assert(present.name == "Песня в подарок" && near(present.slotHours, 2.0) && present.slotRoomId == roomB);
    ServiceParams g;
    g.tariffId = present.id;
    assert(near(gift.price(g, st.catalog().pricingContext(client0, 0, 0)), 200.0));
    assert(near(gift.price(g, st.catalog().pricingContext(client10, 0, 0)), 180.0));
    assert(gift.slotType(g) == std::optional<SessionType>(SessionType::RECORDING) && near(gift.slotHours(g), 2.0));
    g.roomId = roomA;  // слот возможен только в зале из тарифа
    expectThrows<ValidationException>([&gift, &g] { gift.price(g, PricingContext{}); });
    g.roomId = roomB;
    gift.validateParams(g);
    ServiceParams standard;
    standard.tariffId = gift.tariffs()[1].id;
    assert(near(gift.price(standard, st.catalog().pricingContext(client0, 0, 0)), 1500.0));
    assert(gift.slotType(standard) == std::nullopt);
    // Скидка 25% на 1500 = 1125; округление до копеек
    assert(near(discountedPrice(80.0, 33.0), 53.6));
    assert(near(discountedPrice(250.0, 12.5), 218.75));
    assert(near(roundMoney(10.006), 10.01));
}

void testDemoCatalogAndStorage() {
    Studio st;
    seedDemoData(st);
    assert(st.catalog().services().size() == 7);
    int tariffs = 0;
    for (const auto& s : st.catalog().services()) {
        assert(s->isSellable());
        tariffs += static_cast<int>(s->tariffs().size());
    }
    assert(tariffs == 2 + 3 + 3 + 4 + 2);
    assert(findByName(st, "Дистрибуция")->wizardTemplate() == WizardTemplate::RELEASE);
    assert(findByName(st, "Запись трека")->requiredSkills().has(Skill::RECORDING));
    assert(findByName(st, "Сведение и мастеринг")->model() == ServiceModel::PER_TRACK);

    const std::string path = "catalog_test.db";
    Storage::save(st, path);
    Studio loaded;
    Storage::load(loaded, path);
    assert(loaded.catalog().services().size() == 7);
    for (const auto& s : st.catalog().services()) {
        const Service* other = findByName(loaded, s->getName());
        assert(other && other->getId() == s->getId() && other->model() == s->model());
        assert(other->tariffs().size() == s->tariffs().size() && other->isActive() == s->isActive());
        assert(other->requiredSkills() == s->requiredSkills() && other->getSortOrder() == s->getSortOrder());
        for (std::size_t i = 0; i < s->tariffs().size(); ++i) {
            assert(other->tariffs()[i].id == s->tariffs()[i].id && other->tariffs()[i].name == s->tariffs()[i].name);
            assert(near(other->tariffs()[i].price, s->tariffs()[i].price));
            assert(other->tariffs()[i].slotRoomId == s->tariffs()[i].slotRoomId);
        }
    }
    // Повторное сохранение даёт тот же текст (стабильный формат)
    const std::string path2 = "catalog_test2.db";
    Storage::save(loaded, path2);
    std::ifstream a(path);
    std::ifstream b(path2);
    std::stringstream sa;
    std::stringstream sb;
    sa << a.rdbuf();
    sb << b.rdbuf();
    assert(sa.str() == sb.str());
    a.close();
    b.close();

    // Порча файла: активная услуга без тарифов, тариф несуществующей услуги, тариф с несуществующим залом
    auto corrupt = [&sa](std::string_view from, std::string_view to) {
        std::string text = sa.str();
        const auto pos = text.find(from);
        assert(pos != std::string::npos);
        text.replace(pos, from.size(), to);
        std::ofstream out("catalog_bad.db", std::ios::trunc);
        out << text;
    };
    {
        std::string text = sa.str();
        std::string cleaned;
        std::istringstream in(text);
        std::string line;
        while (std::getline(in, line))
            if (line.rfind("TARIFF|3|", 0) != 0) cleaned += line + "\n";  // у услуги #3 нет тарифов, а она активна
        std::ofstream out("catalog_bad.db", std::ios::trunc);
        out << cleaned;
        out.close();
        Studio untouched;
        expectThrows<DataCorruptionException>([&untouched] { Storage::load(untouched, "catalog_bad.db"); });
        assert(untouched.catalog().services().empty());
    }
    corrupt("TARIFF|6|1|", "TARIFF|99|1|");
    {
        Studio untouched;
        expectThrows<DataCorruptionException>([&untouched] { Storage::load(untouched, "catalog_bad.db"); });
    }
    std::remove(path.c_str());
    std::remove(path2.c_str());
    std::remove("catalog_bad.db");
}

void testCatalogPermissions() {
    Studio st;
    AuthService auth(st);
    ServiceCatalog catalog(st, auth);
    seedDemoData(st);

    // без входа
    expectThrows<PermissionDeniedException>([&catalog] { catalog.activeServices(); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.service(1); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.createPerTrackService(makeDetails("Х")); });

    auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
    auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
                               Client(0, "Артист", "+375293333333", "a1@s.by", "Band", 0));
    auth.login("artist1", "Client1@2026", kNow);
    assert(catalog.activeServices().size() == 7);
    assert(catalog.activeServices().front()->getName() == "Запись трека");
    assert(catalog.activeServices().back()->getName() == "Дистрибуция");
    catalog.service(1);
    expectThrows<PermissionDeniedException>([&catalog] { catalog.allServices(); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.createHourlyService(makeDetails("Х"), HourlyMode::RENTAL); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.updateDetails(1, makeDetails("Х")); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.setActive(1, false); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.removeService(1); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.addTariff(3, makeTariff("Х", 1.0)); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.updateTariff(3, makeTariff("Х", 1.0)); });
    expectThrows<PermissionDeniedException>([&catalog] { catalog.removeTariff(3, 1); });
    ServiceParams p;
    p.roomId = 2;
    p.hours = 2.0;
    assert(near(catalog.quotePrice(1, p, 1), 90.0));  // Иван Петров, скидка 10%: 50 * 2 * 0.9
    auth.logout();

    auth.login("admin", "Studio@2026", kNow);
    assert(catalog.allServices().size() == 7);
    const int a = catalog.createPerTrackService(makeDetails("Мастеринг отдельно"));
    assert(st.catalog().services().get(a)->getName() == "Мастеринг отдельно" && !st.catalog().services().get(a)->isActive());
    expectThrows<ValidationException>([&catalog] { catalog.createPerTrackService(makeDetails("мастеринг ОТДЕЛЬНО")); });
    expectThrows<ConstraintViolationException>([&catalog, &a] { catalog.setActive(a, true); });  // нет тарифов
    const int t = catalog.addTariff(a, makeTariff("Стандарт", 60.0));
    expectThrows<ValidationException>([&catalog, &a] { catalog.addTariff(a, makeTariff("Стандарт", 70.0)); });
    catalog.setActive(a, true);
    catalog.updateTariff(a, [&st, &a, &t] { Tariff x = st.catalog().services().get(a)->tariff(t); x.price = 65.0; return x; }());
    assert(near(st.catalog().services().get(a)->tariff(t).price, 65.0));
    expectThrows<ConstraintViolationException>([&catalog, &a, &t] { catalog.removeTariff(a, t); });
    expectThrows<NotFoundException>([&catalog] { catalog.addTariff(999, makeTariff("Х", 1.0)); });
    // зал в тарифе должен существовать
    const int f = catalog.createFixedTariffService(makeDetails("Подарочный сертификат"), WizardTemplate::BRIEF);
    expectThrows<NotFoundException>([&catalog, &f] { catalog.addTariff(f, makeTariff("Т", 50.0, 1.0, 99)); });
    catalog.addTariff(f, makeTariff("Т", 50.0, 1.0, 1));
    expectThrows<ValidationException>([&catalog] { catalog.createFixedTariffService(makeDetails("Н"), WizardTemplate::SLOT); });
    // правка полей: ошибка не оставляет частичных изменений
    ServiceDetails d = makeDetails("Мастеринг новый");
    d.imageKey = "плохой ключ";
    expectThrows<ValidationException>([&catalog, &a, &d] { catalog.updateDetails(a, d); });
    assert(st.catalog().services().get(a)->getName() == "Мастеринг отдельно" && st.catalog().services().get(a)->getImageKey() == "key_1");
    d.imageKey = "ok-key";
    d.sortOrder = 0;
    catalog.updateDetails(a, d);
    assert(st.catalog().services().get(a)->getName() == "Мастеринг новый" && st.catalog().services().get(a)->getSortOrder() == 0);
    expectThrows<ValidationException>([&catalog, &a] { catalog.updateDetails(a, makeDetails("Запись трека")); });  // имя занято
    catalog.updateDetails(a, d);  // своё же имя разрешено
    // отключение скрывает услугу от клиентов, но не от админа
    catalog.setActive(a, false);
    assert(catalog.activeServices().size() == 7);
    catalog.setActive(a, true);
    assert(catalog.activeServices().size() == 8 && catalog.activeServices().front()->getId() == a);
    auth.logout();
    auth.login("artist1", "Client1@2026", kNow);
    assert(catalog.activeServices().front()->getId() == a);
    auth.logout();
    auth.login("admin", "Studio@2026", kNow);
    catalog.setActive(a, false);
    auth.logout();
    auth.login("artist1", "Client1@2026", kNow);
    expectThrows<PermissionDeniedException>([&catalog, &a] { catalog.service(a); });
    auth.logout();
    auth.login("admin", "Studio@2026", kNow);
    catalog.service(a);
    catalog.removeService(a);
    expectThrows<NotFoundException>([&catalog, &a] { catalog.service(a); });
}

}  // namespace

int main() {
    testTariffValidation();
    testServiceFieldsAndModels();
    testPricing();
    testDemoCatalogAndStorage();
    testCatalogPermissions();
    std::cout << "OK\n";
    return 0;
}
