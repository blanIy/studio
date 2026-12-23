#include "Storage.h"

#include <format>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>

#include "BookingRequest.h"
#include "Exceptions.h"
#include "Utils.h"

namespace {

    constexpr const char* kHeader = "STUDIO_DB";
    constexpr const char* kVersion = "2";

    std::string now() {
        const std::time_t t = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &t);
#else
        localtime_r(&t, &local);
#endif
        std::ostringstream o;
        o << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
        return o.str();
    }

    void parseRecord(Studio& s, const std::vector<std::string>& f) {
        const std::string& tag = f[0];
        const std::vector<std::string> rest(f.begin() + 1, f.end());
        if (tag == "CLIENT") s.persistence().restore(Client::fromFields(rest));
        else if (tag == "ENGINEER") s.persistence().restore(SoundEngineer::fromFields(rest));
        else if (tag == "USER") s.persistence().restore(User::fromFields(rest));
        else if (tag == "PRODUCER") s.persistence().restore(Producer::fromFields(rest));
        else if (tag == "EQUIP") s.persistence().restore(Equipment::fromFields(rest));
        else if (tag == "ROOM") s.persistence().restore(StudioRoom::fromFields(rest));
        else if (tag == "PROJECT") s.persistence().restore(Project::fromFields(rest));
        else if (tag == "TRACK") s.persistence().restore(Track::fromFields(rest));
        else if (tag == "SESSION") s.persistence().restore(sessionFromFields(rest));
        else if (tag == "INVOICE") s.persistence().restore(Invoice::fromFields(rest));
        else if (tag == "REQUEST") s.persistence().restore(BookingRequest::fromFields(rest));
        else if (tag == "AUDIT") s.persistence().restore(AuditEntry::fromFields(rest));
        else if (tag == "NOTIFICATION") s.persistence().restore(Notification::fromFields(rest));
        else if (tag == "OFFER") s.persistence().restore(RescheduleOffer::fromFields(rest));
        else if (tag == "ORDER") s.persistence().restore(Order::fromFields(rest));
        else if (tag == "ORDERITEM") s.persistence().restore(OrderItem::fromFields(rest));
        else if (tag == "SERVICE") s.persistence().restore(serviceFromFields(rest));
        else if (tag == "TARIFF") {
            int serviceId = 0;
            Tariff t = Tariff::fromFields(rest, serviceId);
            s.persistence().restoreTariff(serviceId, std::move(t));
        }
        else throw ValidationException("неизвестный тип записи «" + tag + "»");
    }

}

void Storage::save(const Studio& studio, const std::filesystem::path& path) {
    std::filesystem::path tmpPath = path;
    tmpPath += ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::trunc);
        if (!out) throw FileException("не удалось открыть файл для записи: " + tmpPath.string());
        out << kHeader << '|' << kVersion << '\n';
        for (const auto& x : studio.queries().clients()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().engineers()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().users()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().producers()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().equipment()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().rooms()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().projects()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().tracks()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().sessions()) out << x->toRecord() << '\n';
        for (const auto& x : studio.queries().invoices()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().requests()) out << x.toRecord() << '\n';
        for (const auto& x : studio.catalog().services()) {
            out << x->toRecord() << '\n';
            for (const std::string& line : x->tariffRecords()) out << line << '\n';
        }
        for (const auto& x : studio.queries().orders()) out << x.toRecord() << '\n';
        for (const auto& x : studio.queries().orderItems()) out << x.toRecord() << '\n';
        for (const auto& x : studio.activity().offers()) out << x.toRecord() << '\n';
        for (const auto& x : studio.activity().notifications()) out << x.toRecord() << '\n';
        for (const auto& x : studio.activity().auditLog()) out << x.toRecord() << '\n';
        out.flush();
        if (!out) throw FileException("ошибка записи в файл: " + tmpPath.string());
    }
    std::error_code ec;
    std::filesystem::rename(tmpPath, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        std::filesystem::rename(tmpPath, path, ec);
        if (ec) throw FileException("не удалось заменить файл " + path.string() + ": " + ec.message());
    }
}

void Storage::load(Studio& studio, const std::string& path) {
    std::ifstream in(path);
    if (!in) throw FileException("не удалось открыть файл для чтения: " + path);

    Studio fresh;
    std::string line;
    std::size_t lineNo = 0;
    bool headerSeen = false;
    while (std::getline(in, line)) {
        ++lineNo;
        if (util::trim(line).empty()) continue;
        try {
            const auto fields = util::splitRecord(line);
            if (!headerSeen) {
                if (fields.size() != 2 || fields[0] != kHeader || fields[1] != kVersion)
                    throw ValidationException("неверный заголовок файла");
                headerSeen = true;
            }
            else {
                parseRecord(fresh, fields);
            }
        }
        catch (const DataCorruptionException&) {
            throw;
        }
        catch (const StudioException& e) {
            throw DataCorruptionException(std::format("строка {}: {}", std::to_string(lineNo), e.what()));
        }
    }
    if (in.bad()) throw FileException("ошибка чтения файла: " + path);
    if (!headerSeen) throw DataCorruptionException("файл пуст или не содержит заголовка");
    try {
        fresh.catalog().validateCatalog();
    }
    catch (const StudioException& e) {
        throw DataCorruptionException(e.what());
    }
    auto logger = studio.activity().logger();
    studio = std::move(fresh);
    studio.activity().setLogger(std::move(logger));
}

void Storage::appendLog(const std::string& path, const std::string& message) {
    std::ofstream out(path, std::ios::app);
    if (!out) throw FileException("не удалось открыть журнал: " + path);
    out << '[' << now() << "] " << message << '\n';
    if (!out) throw FileException("ошибка записи в журнал: " + path);
}

void Storage::writeReport(const Studio& studio, const std::string& path) {
    std::ofstream out(path, std::ios::trunc);
    if (!out) throw FileException("не удалось открыть файл отчёта: " + path);
    const StudioStats st = studio.queries().statistics();
    out << "ОТЧЁТ ПО СТУДИИ ЗВУКОЗАПИСИ\nСформирован: " << now() << "\n\n";
    out << "Клиентов: " << st.clients << "\nЗвукорежиссёров: " << st.engineers << "\nЗалов: " << st.rooms
        << "\nЕдиниц оборудования: " << st.equipment << "\nПроектов: " << st.projects << "\n";
    out << "Сессий всего: " << st.sessionsTotal << " (подтверждено: " << st.sessionsConfirmed
        << ", отменено: " << st.sessionsCancelled << ")\n";
    out << "Заявок всего: " << st.requestsTotal << " (ожидают: " << st.requestsPending << ")\n";
    out << "Оплачено: " << util::formatMoney(st.revenuePaid) << "\nОжидает оплаты: " << util::formatMoney(st.revenueUnpaid) << "\n\n";

    out << "РАСПИСАНИЕ (по возрастанию времени начала)\n";
    for (const Session* s : studio.queries().sessionsSortedByStart()) out << "  " << *s << '\n';

    out << "\nСЧЕТА\n";
    for (const auto& i : studio.queries().invoices()) out << "  " << i << '\n';

    out << "\nЗАЯВКИ НА БРОНИРОВАНИЕ\n";
    for (const auto& r : studio.queries().requests()) out << "  " << r << '\n';

    out << "\nВЫРУЧКА ПО КЛИЕНТАМ (оплаченные счета)\n";
    for (const auto& [clientId, sum] : studio.queries().revenueByClient()) {
        const Client* c = studio.queries().clients().find(clientId);
        out << "  " << (c ? c->getName() : std::format("клиент #{}", std::to_string(clientId))) << ": " << util::formatMoney(sum) << '\n';
    }

    out << "\nОБОРУДОВАНИЕ НА РЕМОНТЕ\n";
    const auto broken = studio.queries().brokenEquipment();
    if (broken.empty()) out << "  нет\n";
    for (const Equipment* e : broken) out << "  " << *e << '\n';
    if (!out) throw FileException("ошибка записи отчёта: " + path);
}