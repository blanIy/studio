#include "ConsoleUI.h"
#include "OperationBoundary.h"

#include <cstdio>
#include <format>
#include <array>
#include <chrono>
#include <ctime>
#include <functional>
#include <iostream>

#include "DemoData.h"
#include "Exceptions.h"
#include "PasswordPolicy.h"
#include "Storage.h"
#include "Utils.h"

namespace {

    void reportConsoleException(const std::exception& error) {
        if (const auto* typed = dynamic_cast<const AuthenticationException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Вход] " << e.what() << '\n';
            return;
        }
        if (const auto* typed = dynamic_cast<const AccountLockedException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Блокировка] " << e.what() << '\n';
            return;
        }
        if (const auto* typed = dynamic_cast<const WeakPasswordException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Слабый пароль]\n";
            for (const auto& v : e.violations()) {
                std::cout << "  - " << v << '\n';
            }
            return;
        }
        if (const auto* typed = dynamic_cast<const PermissionDeniedException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Доступ запрещён] " << e.what() << '\n';
            return;
        }
        if (const auto* typed = dynamic_cast<const ScheduleConflictException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Конфликт] " << e.what() << "\n  Подсказка: воспользуйтесь поиском свободного окна в меню «Сессии».\n";
            return;
        }
        if (const auto* typed = dynamic_cast<const EquipmentUnavailableException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Оборудование] " << e.what() << "\n  Подсказка: отметьте прибор исправным или уберите его из зала.\n";
            return;
        }
        if (const auto* typed = dynamic_cast<const NotFoundException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Не найдено] " << e.what() << "\n  Подсказка: проверьте введённый ID в списке.\n";
            return;
        }
        if (const auto* typed = dynamic_cast<const ValidationException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Ввод] " << e.what() << "\n  Повторите операцию.\n";
            return;
        }
        if (const auto* typed = dynamic_cast<const FileException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Файл] " << e.what() << '\n';
            return;
        }
        if (const auto* typed = dynamic_cast<const StudioException*>(&error)) {
            const auto& e = *typed;
            std::cout << "[Ошибка] " << e.what() << '\n';
            return;
        }
        const auto& e = error;
        std::cout << "[Системная ошибка] " << e.what() << '\n';
    }

    template <typename F>
    void guarded(F&& action) {
        operation::run(std::forward<F>(action), reportConsoleException);
    }

    DateTime askDateTime(const std::string& prompt) {
        return DateTime::parse(util::readLine(std::cin, prompt + " (ГГГГ-ММ-ДД ЧЧ:ММ)"));
    }

}

ConsoleUI::ConsoleUI(Studio& studio, std::string dataFile, std::string logFile, std::string reportFile)
    : studio_(studio),
    auth_(studio),
    dataFile_(std::move(dataFile)),
    logFile_(std::move(logFile)),
    reportFile_(std::move(reportFile)) {
    studio_.activity().setLogger([this](const std::string& msg) {
        try {
            Storage::appendLog(logFile_, msg);
        }
        catch (const FileException&) {
            std::fputs("console/ConsoleUI.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
        }
        });
}

DateTime ConsoleUI::currentDateTime() const {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm tmLocal{};
#ifdef _WIN32
    localtime_s(&tmLocal, &now);
#else
    localtime_r(&now, &tmLocal);
#endif
    return DateTime(tmLocal.tm_year + 1900, tmLocal.tm_mon + 1, tmLocal.tm_mday, tmLocal.tm_hour, tmLocal.tm_min);
}

int ConsoleUI::choose(const std::string& title, const std::vector<std::string>& items, const std::string& zeroLabel) const {
    std::cout << "\n=== " << title << " ===\n";
    for (std::size_t i = 0; i < items.size(); ++i) std::cout << i + 1 << ". " << items[i] << '\n';
    std::cout << "0. " << zeroLabel << '\n';
    try {
        return util::parseInt(util::readLine(std::cin, "Выбор"), "пункт меню");
    }
    catch (const ValidationException& e) {
        if (std::cin.eof()) return 0;
        std::cout << e.what() << '\n';
        return -1;
    }
}

void ConsoleUI::run() {
    std::cout << "Информационная система студии звукозаписи\n";
    while (true) {
        if (!auth_.currentUser()) {
            if (!authScreen()) break;
        }
        else {
            mainMenu();
        }
    }
    guarded([this] {
        Storage::save(studio_, dataFile_);
        std::cout << "Данные сохранены в " << dataFile_ << ".\n";
        });
}

bool ConsoleUI::authScreen() {
    if (auth_.needsBootstrap()) {
        std::cout << "\nВ системе нет ни одного администратора. Создайте первую учётную запись администратора.\n";
        bootstrapScreen();
        return !std::cin.eof();
    }

    const int c = choose("АВТОРИЗАЦИЯ", { "Войти в систему", "Зарегистрироваться как клиент" }, "Выход из программы");
    if (c == 0) return false;
    switch (c) {
    case 1: loginScreen(); break;
    case 2: registerClientScreen(); break;
    default: std::cout << "Нет такого пункта.\n";
    }
    return !std::cin.eof();
}

void ConsoleUI::bootstrapScreen() {
    guarded([this] {
        const std::string login = util::readLine(std::cin, "Логин администратора (4-20 символов)");
        const std::string password = util::readLine(std::cin, "Пароль");
        std::cout << "Надёжность пароля: " << PasswordPolicy::strengthScore(password) << "/4\n";
        const std::string confirm = util::readLine(std::cin, "Подтверждение пароля");
        const int id = auth_.bootstrapAdmin(login, password, confirm);
        std::cout << "Администратор создан (ID пользователя #" << id << "). Теперь выполните вход.\n";
        });
}

void ConsoleUI::registerClientScreen() {
    guarded([this] {
        const std::string login = util::readLine(std::cin, "Логин (4-20 символов)");
        const std::string password = util::readLine(std::cin, "Пароль");
        std::cout << "Надёжность пароля: " << PasswordPolicy::strengthScore(password) << "/4\n";
        const std::string confirm = util::readLine(std::cin, "Подтверждение пароля");

        Client cl;
        cl.setName(util::readLine(std::cin, "ФИО"));
        cl.setPhone(util::readLine(std::cin, "Телефон"));
        cl.setEmail(util::readLine(std::cin, "Email"));
        cl.setBandName(util::readLine(std::cin, "Название группы/артиста"));
        cl.setDiscountPercent(0.0);

        const int userId = auth_.registerClientAccount(login, password, confirm, std::move(cl));
        std::cout << "Регистрация завершена (ID пользователя #" << userId << "). Теперь выполните вход.\n";
        });
}

void ConsoleUI::loginScreen() {
    guarded([this] {
        const std::string login = util::readLine(std::cin, "Логин");
        const std::string password = util::readLine(std::cin, "Пароль");
        const User& u = auth_.login(login, password, currentDateTime());
        std::cout << "Добро пожаловать, " << u.getLogin() << " (" << roleLabel(u.getRole()) << ")!\n";
        });
}

void ConsoleUI::mainMenu() {
    const User* user = auth_.currentUser();
    if (!user) return;
    const Role role = user->getRole();

    std::vector<std::string> labels;
    std::vector<std::function<void()>> actions;

    if (can(role, Permission::ManageClients)) {
        labels.emplace_back("Клиенты");
        actions.emplace_back([this] { clientsMenu(); });
    }
    if (can(role, Permission::ManageStaff)) {
        labels.emplace_back("Персонал (звукорежиссёры, продюсеры)");
        actions.emplace_back([this] { staffMenu(); });
    }
    if (can(role, Permission::ManageRooms) || can(role, Permission::ManageEquipment) || can(role, Permission::ReportEquipmentState)) {
        labels.emplace_back("Залы и оборудование");
        actions.emplace_back([this] { roomsMenu(); });
    }
    if (can(role, Permission::ManageProjects) || can(role, Permission::ViewOwnProjects)) {
        labels.emplace_back("Проекты");
        actions.emplace_back([this] { projectsMenu(); });
    }
    if (can(role, Permission::ViewAllSchedule) || can(role, Permission::ViewOwnSchedule) ||
        can(role, Permission::PlanSessions) || can(role, Permission::ConfirmSessions)) {
        labels.emplace_back("Сессии записи");
        actions.emplace_back([this] { sessionsMenu(); });
    }
    if (can(role, Permission::ManageInvoices)) {
        labels.emplace_back("Счета и оплата");
        actions.emplace_back([this] { invoicesMenu(); });
    }
    if (can(role, Permission::ViewReports)) {
        labels.emplace_back("Отчёты и статистика");
        actions.emplace_back([this] { reportsMenu(); });
    }
    if (can(role, Permission::ManageUsers)) {
        labels.emplace_back("Учётные записи");
        actions.emplace_back([this] { usersMenu(); });
        labels.emplace_back("Файлы (сохранить/загрузить)");
        actions.emplace_back([this] { fileMenu(); });
        labels.emplace_back("Заполнить демо-данными");
        actions.emplace_back([this] {
            guarded([this] {
                auth_.require(Permission::ManageUsers);
                seedDemoData(studio_);
                std::cout << "Демо-данные добавлены.\n";
                });
            });
    }

    labels.emplace_back("Сменить пароль");
    actions.emplace_back([this] { accountMenu(); });

    const std::string title = "ГЛАВНОЕ МЕНЮ [" + user->getLogin() + " | " + roleLabel(role) + "]";
    const int c = choose(title, labels, "Выйти из аккаунта");
    if (c == 0) {
        auth_.logout();
        std::cout << "Вы вышли из учётной записи.\n";
        return;
    }
    if (c < 1 || static_cast<std::size_t>(c) > actions.size()) {
        std::cout << "Нет такого пункта.\n";
        return;
    }
    actions[static_cast<std::size_t>(c - 1)]();
}

void ConsoleUI::usersMenu() {
    while (true) {
        const int c = choose("УЧЁТНЫЕ ЗАПИСИ", { "Список пользователей", "Создать аккаунт сотрудника (админ / звукорежиссёр)" });
        if (c == 0) return;
        guarded([&c, this] { handleUserChoice(c); });
    }
}

void ConsoleUI::accountMenu() {
    guarded([this] {
        const std::string oldPass = util::readLine(std::cin, "Текущий пароль");
        const std::string newPass = util::readLine(std::cin, "Новый пароль");
        std::cout << "Надёжность пароля: " << PasswordPolicy::strengthScore(newPass) << "/4\n";
        const std::string confirm = util::readLine(std::cin, "Подтверждение нового пароля");
        auth_.changePassword(oldPass, newPass, confirm);
        std::cout << "Пароль успешно изменён.\n";
        });
}

void ConsoleUI::clientsMenu() {
    while (true) {
        const int c = choose("КЛИЕНТЫ", { "Список", "Добавить", "Изменить скидку", "Удалить", "Поиск (имя/группа, диапазон скидки)" });
        if (c == 0) return;
        guarded([&c, this] { handleClientChoice(c); });
    }
}

void ConsoleUI::staffMenu() {
    while (true) {
        const int c = choose("ПЕРСОНАЛ", { "Все участники (полиморфный вывод)", "Добавить звукорежиссёра", "Добавить продюсера",
                                          "Удалить звукорежиссёра", "Удалить продюсера" });
        if (c == 0) return;
        guarded([&c, this] { handleStaffChoice(c); });
    }
}

void ConsoleUI::roomsMenu() {
    const User* user = auth_.currentUser();
    if (!user) return;
    const Role role = user->getRole();

    while (true) {
    using enum Permission;
        std::vector<std::string> items;
        std::vector<int> codes;

        if (can(role, ManageRooms)) {
            items.emplace_back("Список залов"); codes.push_back(1);
            items.emplace_back("Добавить зал"); codes.push_back(2);
        }
        if (can(role, ManageEquipment) || can(role, ReportEquipmentState)) {
            items.emplace_back("Список оборудования"); codes.push_back(3);
        }
        if (can(role, ManageEquipment)) {
            items.emplace_back("Добавить оборудование"); codes.push_back(4);
            items.emplace_back("Установить оборудование в зал"); codes.push_back(5);
            items.emplace_back("Снять оборудование из зала"); codes.push_back(6);
        }
        if (can(role, ReportEquipmentState)) {
            items.emplace_back("Отметить неисправным"); codes.push_back(7);
            items.emplace_back("Отметить исправным"); codes.push_back(8);
        }
        if (can(role, ManageEquipment)) {
            items.emplace_back("Удалить оборудование"); codes.push_back(9);
        }

        const auto selected = chooseCode("ЗАЛЫ И ОБОРУДОВАНИЕ", items, codes);
        if (!selected.has_value()) return;
        if (*selected < 0) continue;
        const int code = *selected;
        guarded([&code, this] { handleRoomChoice(code); });
    }
}

void ConsoleUI::projectsMenu() {
    const User* user = auth_.currentUser();
    if (!user) return;
    const Role role = user->getRole();

    while (true) {
        std::vector<std::string> items;
        std::vector<int> codes;

        if (role == Role::CLIENT) {
            items.emplace_back("Мои проекты"); codes.push_back(10);
        }
        else {
            items.emplace_back("Список"); codes.push_back(1);
        }
        if (role == Role::ADMIN) {
            items.emplace_back("Создать проект"); codes.push_back(2);
        }
        if (can(role, Permission::ManageProjects)) {
            items.emplace_back("Перевести на следующий этап"); codes.push_back(3);
        }
        if (role == Role::ADMIN) {
            items.emplace_back("Удалить"); codes.push_back(4);
        }

        const auto selected = chooseCode("ПРОЕКТЫ", items, codes);
        if (!selected.has_value()) return;
        if (*selected < 0) continue;
        const int code = *selected;
        guarded([&code, &user, &role, this] { handleProjectChoice(code, user, role); });
    }
}

void ConsoleUI::createSession() {
    auth_.require(Permission::PlanSessions);
    const int t = util::readInt(std::cin, "Тип (1-запись, 2-сведение, 3-мастеринг, 4-репетиция)");
    if (t < 1 || t > 4) throw ValidationException("тип сессии должен быть от 1 до 4");
    const auto type = static_cast<SessionType>(t - 1);

    SessionData d;
    d.clientId = util::readInt(std::cin, "ID клиента");
    d.engineerId = util::readInt(std::cin, "ID звукорежиссёра");
    d.roomId = util::readInt(std::cin, "ID зала");
    d.projectId = util::readInt(std::cin, "ID проекта (0 - без проекта, только репетиция)");
    d.producerId = util::readInt(std::cin, "ID продюсера (0 - без продюсера)");
    d.start = askDateTime("Начало");
    d.durationHours = util::readDouble(std::cin, "Длительность, ч (0.5-12)");
    d.rentedEquipmentIds = util::parseIntList(util::readLine(std::cin, "ID арендуемого оборудования через запятую (пусто - нет)"));
    static std::array<const char*, 4> labels = {{ "Число треков", "Число стемов", "Число форматов выдачи", "Число музыкантов" }};
    const int param = util::readInt(std::cin, labels[t - 1]);

    const int id = studio_.schedule().planSession(type, std::move(d), param);
    std::cout << "Сессия #" << id << " запланирована. Предварительная стоимость: "
        << util::formatMoney(studio_.schedule().calculateSessionCost(id)) << ".\nДля резервирования времени подтвердите её.\n";
}

void ConsoleUI::sessionsMenu() {
    const User* user = auth_.currentUser();
    if (!user) return;
    const Role role = user->getRole();

    while (true) {
        std::vector<std::string> items;
        std::vector<int> codes;

        if (can(role, Permission::ViewAllSchedule)) {
            items.emplace_back("Список (все по времени)"); codes.push_back(1);
        }
        if (can(role, Permission::ViewOwnSchedule)) {
            items.emplace_back("Мои сессии"); codes.push_back(7);
        }
        if (can(role, Permission::PlanSessions)) {
            items.emplace_back("Запланировать сессию"); codes.push_back(2);
        }
        if (can(role, Permission::ConfirmSessions)) {
            items.emplace_back("Подтвердить сессию"); codes.push_back(3);
            items.emplace_back("Отменить сессию"); codes.push_back(4);
            items.emplace_back("Рассчитать стоимость"); codes.push_back(5);
            items.emplace_back("Найти свободное окно"); codes.push_back(6);
        }

        const auto selected = chooseCode("СЕССИИ", items, codes);
        if (!selected.has_value()) return;
        if (*selected < 0) continue;
        const int code = *selected;
        guarded([&code, &user, &role, this] { handleSessionChoice(code, user, role); });
    }
}

void ConsoleUI::invoicesMenu() {
    while (true) {
        const int c = choose("СЧЕТА", { "Список", "Выставить счёт по сессии", "Принять оплату", "Показать квитанцию" });
        if (c == 0) return;
        guarded([&c, this] {
            auth_.require(Permission::ManageInvoices);
            switch (c) {
            case 1: studio_.queries().invoices().print(std::cout); break;
            case 2: {
                const int id = studio_.schedule().issueInvoice(util::readInt(std::cin, "ID подтверждённой сессии"));
                std::cout << "Выставлен счёт #" << id << ".\n";
                break;
            }
            case 3: {
                const int id = util::readInt(std::cin, "ID счёта");
                studio_.schedule().payInvoice(id, askDateTime("Дата и время оплаты"));
                std::cout << studio_.queries().invoices().get(id).getReceiptDetails();
                break;
            }
            case 4: std::cout << studio_.queries().invoices().get(util::readInt(std::cin, "ID счёта")).getReceiptDetails(); break;
            default: std::cout << "Нет такого пункта.\n";
            }
            });
    }
}

void ConsoleUI::printStatistics() const {
    const StudioStats st = studio_.queries().statistics();
    std::cout << "Клиентов: " << st.clients << ", звукорежиссёров: " << st.engineers << ", залов: " << st.rooms
        << ", оборудования: " << st.equipment << ", проектов: " << st.projects << '\n'
        << "Сессий: " << st.sessionsTotal << " (подтверждено " << st.sessionsConfirmed << ", отменено " << st.sessionsCancelled << ")\n"
        << "Оплачено: " << util::formatMoney(st.revenuePaid) << ", ожидает оплаты: " << util::formatMoney(st.revenueUnpaid) << '\n';
    if (st.maxInvoice) {
        std::cout << "Максимальный счёт: #" << st.maxInvoice->getId() << " (" << util::formatMoney(st.maxInvoice->getAmount()) << "), минимальный: #"
            << st.minInvoice->getId() << " (" << util::formatMoney(st.minInvoice->getAmount()) << "), средний: "
            << util::formatMoney(st.averageInvoice) << '\n';
    }
    if (const Client* top = studio_.people().topClient()) std::cout << "Клиент с наибольшей выручкой: " << top->getName() << '\n';
}

void ConsoleUI::reportsMenu() const {
    while (true) {
        const int c = choose("ОТЧЁТЫ", { "Общая статистика", "Сессии по типам", "Загрузка звукорежиссёров (часы)", "Оборудование по типам",
                                        "Неисправное оборудование", "Жанры проектов", "Последние события", "Сформировать текстовый отчёт в файл" });
        if (c == 0) return;
        guarded([&c, this] { handleReportChoice(c); });
    }
}

void ConsoleUI::fileMenu() {
    while (true) {
        const int c = choose("ФАЙЛЫ", { "Сохранить данные", "Загрузить данные" });
        if (c == 0) return;
        guarded([&c, this] {
            auth_.require(Permission::ManageUsers);
            if (c == 1) {
                Storage::save(studio_, dataFile_);
                std::cout << "Сохранено в " << dataFile_ << ".\n";
            }
            else if (c == 2) {
                Storage::load(studio_, dataFile_);
                auth_.logout();
                std::cout << "Данные загружены из " << dataFile_ << ". Выполните вход заново.\n";
            }
            else {
                std::cout << "Нет такого пункта.\n";
            }
            });
    }
}
void ConsoleUI::handleUserChoice(int c) {

    auth_.require(Permission::ManageUsers);
    switch (c) {
    case 1:
        studio_.queries().users().print(std::cout);
        break;
    case 2: {
        using enum Role;
        const int r = util::readInt(std::cin, "Роль (1-Администратор, 2-Звукорежиссёр)");
        if (r != 1 && r != 2) throw ValidationException("роль должна быть 1 или 2");
        const Role role = (r == 1) ? ADMIN : ENGINEER;
        int linkedId = 0;
        if (role == ENGINEER) {
            linkedId = util::readInt(std::cin, "ID существующего звукорежиссёра");
        }
        const std::string login = util::readLine(std::cin, "Логин");
        const std::string password = util::readLine(std::cin, "Пароль");
        const int id = auth_.createStaffAccount(login, password, role, linkedId);
        std::cout << "Создана учётная запись #" << id << ".\n";
        break;
    }
    default:
        std::cout << "Нет такого пункта.\n";
    }
}

void ConsoleUI::handleClientChoice(int c) {

    auth_.require(Permission::ManageClients);
    switch (c) {
    case 1: studio_.queries().clients().print(std::cout); break;
    case 2: {
        Client cl;
        std::cin >> cl;
        std::cout << "Добавлен клиент с ID " << studio_.people().registerClient(std::move(cl)) << ".\n";
        break;
    }
    case 3: {
        const int id = util::readInt(std::cin, "ID клиента");
        studio_.people().setClientDiscount(id, util::readDouble(std::cin, "Новая скидка, %"));
        break;
    }
    case 4: studio_.people().removeClient(util::readInt(std::cin, "ID клиента")); break;
    case 5: {
        const std::string sub = util::readLine(std::cin, "Часть имени/группы (пусто - любой)");
        const double mn = util::readDouble(std::cin, "Скидка от, %");
        const double mx = util::readDouble(std::cin, "Скидка до, %");
        const auto found = studio_.people().findClients(sub, mn, mx);
        for (const Client* p : found) std::cout << *p << '\n';
        std::cout << "Найдено: " << found.size() << '\n';
        break;
    }
    default: std::cout << "Нет такого пункта.\n";
    }
}

void ConsoleUI::handleStaffChoice(int c) {

    auth_.require(Permission::ManageStaff);
    switch (c) {
    case 1:
        for (const Person* p : studio_.people().allPeople())
            std::cout << *p << (p->hourlyCost() > 0 ? "" : "  (почасовой оплаты нет)") << '\n';
        break;
    case 2: {
        SoundEngineer e;
        std::cin >> e;
        std::cout << "Добавлен звукорежиссёр с ID " << studio_.people().registerEngineer(std::move(e)) << ".\n";
        break;
    }
    case 3: {
        Producer p;
        std::cin >> p;
        std::cout << "Добавлен продюсер с ID " << studio_.people().registerProducer(std::move(p)) << ".\n";
        break;
    }
    case 4: studio_.people().removeEngineer(util::readInt(std::cin, "ID звукорежиссёра")); break;
    case 5: studio_.people().removeProducer(util::readInt(std::cin, "ID продюсера")); break;
    default: std::cout << "Нет такого пункта.\n";
    }
}

void ConsoleUI::handleRoomChoice(int code) {

    switch (code) {
        using enum Permission;
    case 1:
        auth_.require(ManageRooms);
        studio_.queries().rooms().print(std::cout);
        break;
    case 2: {
        auth_.require(ManageRooms);
        StudioRoom r;
        std::cin >> r;
        std::cout << "Добавлен зал с ID " << studio_.people().registerRoom(std::move(r)) << ".\n";
        break;
    }
    case 3:
        auth_.require(ReportEquipmentState);
        studio_.queries().equipment().print(std::cout);
        break;
    case 4: {
        auth_.require(ManageEquipment);
        Equipment e;
        std::cin >> e;
        std::cout << "Добавлено оборудование с ID " << studio_.people().registerEquipment(std::move(e)) << ".\n";
        break;
    }
    case 5: {
        auth_.require(ManageEquipment);
        const int room = util::readInt(std::cin, "ID зала");
        studio_.people().installEquipment(room, util::readInt(std::cin, "ID оборудования"));
        break;
    }
    case 6: {
        auth_.require(ManageEquipment);
        const int room = util::readInt(std::cin, "ID зала");
        studio_.people().uninstallEquipment(room, util::readInt(std::cin, "ID оборудования"));
        break;
    }
    case 7:
        auth_.require(ReportEquipmentState);
        studio_.people().reportBroken(util::readInt(std::cin, "ID оборудования"));
        break;
    case 8:
        auth_.require(ReportEquipmentState);
        studio_.people().repairEquipment(util::readInt(std::cin, "ID оборудования"));
        break;
    case 9:
        auth_.require(ManageEquipment);
        studio_.people().removeEquipment(util::readInt(std::cin, "ID оборудования"));
        break;
    default:
        // Menu codes are checked against the available actions before dispatch.
        break;
    }
}

void ConsoleUI::handleProjectChoice(int code, const User* user, Role role) {

    switch (code) {
    case 10: {
        auth_.require(Permission::ViewOwnProjects);
        const int cid = user->getLinkedPersonId();
        const auto own = studio_.queries().projects().findAll([cid](const Project& p) { return p.getClientId() == cid; });
        if (own.empty()) std::cout << "(у вас пока нет проектов)\n";
        for (const Project* p : own) std::cout << *p << '\n';
        break;
    }
    case 1:
        auth_.require(Permission::ManageProjects);
        studio_.queries().projects().print(std::cout);
        break;
    case 2: {
        auth_.require(Permission::ManageProjects);
        if (role != Role::ADMIN) throw PermissionDeniedException("создание проекта");
        Project p;
        std::cin >> p;
        std::cout << "Создан проект с ID " << studio_.people().createProject(std::move(p)) << ".\n";
        break;
    }
    case 3: {
        auth_.require(Permission::ManageProjects);
        const int id = util::readInt(std::cin, "ID проекта");
        const auto next = static_cast<int>(studio_.queries().projects().get(id).getStatus()) + 1;
        if (next > static_cast<int>(ProjectStatus::MASTERED)) throw ConstraintViolationException("проект уже завершён");
        studio_.people().advanceProject(id, static_cast<ProjectStatus>(next));
        std::cout << "Проект переведён на этап «" << statusLabel(static_cast<ProjectStatus>(next)) << "».\n";
        break;
    }
    case 4:
        auth_.require(Permission::ManageProjects);
        if (role != Role::ADMIN) throw PermissionDeniedException("удаление проекта");
        studio_.people().removeProject(util::readInt(std::cin, "ID проекта"));
        break;
    default:
        // Menu codes are checked against the available actions before dispatch.
        break;
    }
}

void ConsoleUI::handleSessionChoice(int code, const User* user, Role role) {

    switch (code) {
    case 1:
        auth_.require(Permission::ViewAllSchedule);
        for (const Session* s : studio_.queries().sessionsSortedByStart()) std::cout << *s << '\n';
        if (studio_.queries().sessions().empty()) std::cout << "(сессий нет)\n";
        break;
    case 7: {
        auth_.require(Permission::ViewOwnSchedule);
        const int pid = user->getLinkedPersonId();
        bool any = false;
        for (const Session* s : studio_.queries().sessionsSortedByStart()) {
            using enum Role;
            const bool mine = (role == CLIENT && s->clientId() == pid) ||
                (role == ENGINEER && s->engineerId() == pid) ||
                (role == ADMIN);
            if (mine) {
                std::cout << *s << '\n';
                any = true;
            }
        }
        if (!any) std::cout << "(сессий нет)\n";
        break;
    }
    case 2:
        createSession();
        break;
    case 3: {
        auth_.require(Permission::ConfirmSessions);
        const int id = util::readInt(std::cin, "ID сессии");
        studio_.schedule().confirmSession(id);
        std::cout << "Сессия подтверждена.\n";
        break;
    }
    case 4:
        auth_.require(Permission::ConfirmSessions);
        studio_.schedule().cancelSession(util::readInt(std::cin, "ID сессии"));
        break;
    case 5: {
        auth_.require(Permission::ConfirmSessions);
        const int id = util::readInt(std::cin, "ID сессии");
        std::cout << "Стоимость: " << util::formatMoney(studio_.schedule().calculateSessionCost(id)) << '\n';
        break;
    }
    case 6: {
        auth_.require(Permission::ConfirmSessions);
        const int room = util::readInt(std::cin, "ID зала");
        const int eng = util::readInt(std::cin, "ID звукорежиссёра");
        const DateTime day = DateTime::parse(util::readLine(std::cin, "День (ГГГГ-ММ-ДД)"));
        const double h = util::readDouble(std::cin, "Длительность, ч");
        if (auto slot = studio_.schedule().findFreeSlot(room, eng, day, h)) std::cout << "Ближайшее свободное время: " << *slot << '\n';
        else std::cout << "В этот день свободных окон нет.\n";
        break;
    }
    default:
        // Menu codes are checked against the available actions before dispatch.
        break;
    }
}

void ConsoleUI::handleReportChoice(int c) const {

    auth_.require(Permission::ViewReports);
    switch (c) {
    case 1: printStatistics(); break;
    case 2:
        for (const auto& [name, n] : studio_.queries().sessionCountByType()) std::cout << name << ": " << n << '\n';
        break;
    case 3:
        for (const auto& [id, h] : studio_.queries().engineerHours()) {
            const auto* e = studio_.queries().engineers().find(id);
            std::cout << (e ? e->getName() : std::format("#{}", std::to_string(id))) << ": " << h << " ч\n";
        }
        break;
    case 4:
        for (const auto& [type, list] : studio_.queries().equipmentByType()) {
            std::cout << typeLabel(type) << " (" << list.size() << "):\n";
            for (const Equipment* e : list) std::cout << "  " << *e << '\n';
        }
        break;
    case 5: {
        const auto broken = studio_.queries().brokenEquipment();
        for (const Equipment* e : broken) std::cout << *e << '\n';
        if (broken.empty()) std::cout << "Неисправного оборудования нет.\n";
        break;
    }
    case 6:
        for (const auto& g : studio_.queries().projectGenres()) std::cout << g << '\n';
        break;
    case 7:
        for (const auto& msg : studio_.activity().recentActivity()) std::cout << "- " << msg << '\n';
        break;
    case 8:
        Storage::writeReport(studio_, reportFile_);
        std::cout << "Отчёт записан в " << reportFile_ << ".\n";
        break;
    default: std::cout << "Нет такого пункта.\n";
    }
}

std::optional<int> ConsoleUI::chooseCode(const std::string& title, const std::vector<std::string>& items,
                                         const std::vector<int>& codes) const {
    const int choice = choose(title, items);
    if (choice == 0) return std::nullopt;
    if (choice < 1 || static_cast<std::size_t>(choice) > codes.size()) {
        std::cout << "Нет такого пункта.\n";
        return -1;
    }
    return codes[static_cast<std::size_t>(choice - 1)];
}
