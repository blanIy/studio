#include "AppContext.h"

#include <format>
#include <cstdio>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <system_error>

#include <QDate>
#include <QTime>

#include "DemoData.h"
#include "DemoMedia.h"
#include "Exceptions.h"
#include "Person.h"
#include "Storage.h"
#include "User.h"

AppContext::AppContext(const std::filesystem::path& baseDir)
    : dataFilePath_(baseDir / kDefaultDataFileName),
    logFilePath_(baseDir / kDefaultLogFileName),
    auth_(studio_),
    tracks_(studio_, auth_, baseDir / kDefaultMediaDirName),
    bookings_(studio_, auth_),
    catalog_(studio_, auth_),
    checkout_(studio_, auth_, baseDir / kDefaultMediaDirName),
    orders_(studio_, auth_),
    notifications_(studio_, auth_),
    failures_(studio_, auth_),
    reports_(studio_, auth_),
    audit_(studio_, auth_),
    admin_(studio_, auth_) {
    studio_.activity().setClock([]() { return DateTime::now(); });
    const auto logPathStr = logFilePath_.string();
    studio_.activity().setLogger([logPathStr](const std::string& msg) {
        try {
            Storage::appendLog(logPathStr, msg);
        }
        catch (const FileException&) {
            std::fputs("gui/AppContext.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
        }
        });
}

bool AppContext::dataFileExists() const {
    std::error_code ec;
    return std::filesystem::exists(dataFilePath_, ec) && !ec;
}

void AppContext::load() {
    Storage::load(studio_, dataFilePath_.string());
    studio_.activity().setClock([]() { return DateTime::now(); });
    seedDemoMedia(studio_, dataFilePath_.parent_path() / kDefaultMediaDirName);
    auth_.logout();
}

void AppContext::resetEmpty() {
    auto savedLogger = studio_.activity().logger();
    studio_ = Studio();
    studio_.activity().setClock([]() { return DateTime::now(); });
    studio_.activity().setLogger(std::move(savedLogger));
    auth_.logout();
}

void AppContext::save() const {
    Storage::save(studio_, dataFilePath_.string());
}

bool AppContext::saveQuietly() const noexcept {
    try {
        save();
        return true;
    }
    catch (...) {
        return false;
    }
}

QString AppContext::backupDataFile() const {
    std::error_code ec;
    if (!std::filesystem::exists(dataFilePath_, ec) || ec) {
        throw FileException("исходный файл данных не найден: " + dataFilePath_.string());
    }

    const std::time_t nowTime = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tmLocal{};
#ifdef _WIN32
    localtime_s(&tmLocal, &nowTime);
#else
    localtime_r(&nowTime, &tmLocal);
#endif
    std::ostringstream stamp;
    stamp << std::put_time(&tmLocal, "%Y%m%d-%H%M%S");

    std::filesystem::path backupPath = dataFilePath_.parent_path() /
        (dataFilePath_.filename().string() + ".bak-" + stamp.str());
    int suffix = 1;
    while (std::filesystem::exists(backupPath, ec) && !ec) {
        backupPath = dataFilePath_.parent_path() /
            std::format("{}.bak-{}-{}", dataFilePath_.filename().string(), stamp.str(), suffix++);
    }

    std::filesystem::rename(dataFilePath_, backupPath, ec);
    if (ec) {
        throw FileException("не удалось создать резервную копию «" + backupPath.string() + "»: " + ec.message());
    }
    return QString::fromStdString(backupPath.string());
}

DateTime AppContext::now() const {
    return toCoreDateTime(QDateTime::currentDateTime());
}

DateTime AppContext::toCoreDateTime(const QDateTime& qdt) {
    const QDate d = qdt.date();
    const QTime t = qdt.time();
    return DateTime(d.year(), d.month(), d.day(), t.hour(), t.minute());
}

QDateTime AppContext::toQDateTime(const DateTime& dt) {
    const int mins = dt.minuteOfDay();
    const int hour = mins / 60;
    const int minute = mins % 60;
    return QDateTime(QDate(dt.year(), dt.month(), dt.day()), QTime(hour, minute));
}

QString AppContext::dataFilePath() const {
    return QString::fromStdString(dataFilePath_.string());
}

QString AppContext::currentUserDisplayName() const {
    const User* u = auth_.currentUser();
    if (!u) return QString();

    if (u->getRole() == Role::CLIENT) {
        if (const Client* c = studio_.queries().clients().find(u->getLinkedPersonId())) {
            return QString::fromStdString(c->getName());
        }
    }
    else if (u->getRole() == Role::ENGINEER) {
        if (const SoundEngineer* e = studio_.queries().engineers().find(u->getLinkedPersonId())) {
            return QString::fromStdString(e->getName());
        }
    }
    return QString::fromStdString(u->getLogin());
}

int AppContext::currentPersonId() const {
    const User* u = auth_.currentUser();
    return u ? u->getLinkedPersonId() : 0;
}

Role AppContext::currentRole() const {
    const User* u = auth_.currentUser();
    return u ? u->getRole() : Role::CLIENT;
}

void AppContext::onLoggedIn() {
    const DateTime current = now();
    try {
        if (const Role role = currentRole(); role == Role::CLIENT || role == Role::ENGINEER) {
            notifications_.generateReminders(current);
        }
        failures_.processExpiredOffers(current);
    }
    catch (const StudioException&) {
        std::fputs("gui/AppContext.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
        // напоминания не должны мешать входу
    }
    saveQuietly();
}

void AppContext::seedDemo() {
    seedDemoData(studio_);
    seedDemoAccounts(studio_);
    ::seedExtendedDemo(studio_, dataFilePath_.parent_path() / kDefaultMediaDirName);
    seedDemoMedia(studio_, dataFilePath_.parent_path() / kDefaultMediaDirName);
}

ExtendedSeedResult AppContext::seedExtendedDemo() {
    const auto result = ::seedExtendedDemo(studio_, dataFilePath_.parent_path() / kDefaultMediaDirName);
    seedDemoMedia(studio_, dataFilePath_.parent_path() / kDefaultMediaDirName);
    return result;
}
