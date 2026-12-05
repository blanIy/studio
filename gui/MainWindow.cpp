#include "MainWindow.h"

#include <algorithm>
#include <QCloseEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QSize>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QWidget>

#include "AppContext.h"
#include "Branding.h"
#include "ContactsPage.h"
#include "DashboardPage.h"
#include "Exceptions.h"
#include "Icons.h"
#include "Permissions.h"
#include "Person.h"
#include "PlaceholderPage.h"
#include "PublicHomePage.h"
#include "RoomsPage.h"
#include "ServicesPage.h"
#include "TeamPage.h"
#include "ThemeManager.h"
#include "ThemeToggleButton.h"
#include "User.h"
#include "UserChip.h"

MainWindow::MainWindow(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QMainWindow(parent), context_(context), themeManager_(themeManager) {
    setObjectName(QStringLiteral("RootWindow"));
    setWindowTitle(QString::fromUtf8("%1 — %2")
        .arg(QString::fromUtf8(branding::kStudioName.data(),
            static_cast<int>(branding::kStudioName.size())),
            QString::fromUtf8(branding::kAppSubtitle.data(),
                static_cast<int>(branding::kAppSubtitle.size()))));
    setMinimumSize(1024, 600);

    auto* centralContainer = new QWidget(this);
    centralContainer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setCentralWidget(centralContainer);

    auto* rootLayout = new QVBoxLayout(centralContainer);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    setupTopHeader();
    rootLayout->addWidget(headerLogoLabel_->parentWidget());

    splitter_ = new QSplitter(Qt::Horizontal, centralContainer);
    splitter_->setChildrenCollapsible(false);
    splitter_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    sidebar_ = new QWidget(splitter_);
    sidebar_->setObjectName(QStringLiteral("Sidebar"));
    sidebar_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    auto* sidebarLayout = new QVBoxLayout(sidebar_);
    sidebarLayout->setContentsMargins(0, 0, 0, 0);
    sidebarLayout->setSpacing(0);

    navList_ = new QListWidget(sidebar_);
    navList_->setObjectName(QStringLiteral("NavList"));
    navList_->setIconSize(QSize(18, 18));
    navList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navList_->setTextElideMode(Qt::ElideRight);
    navList_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    sidebarLayout->addWidget(navList_);

    splitter_->addWidget(sidebar_);
    splitter_->setCollapsible(0, false);

    stack_ = new QStackedWidget(splitter_);
    stack_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    splitter_->addWidget(stack_);
    splitter_->setCollapsible(1, false);

    splitter_->setStretchFactor(0, 0);
    splitter_->setStretchFactor(1, 1);

    rootLayout->addWidget(splitter_, 1);

    connect(navList_, &QListWidget::currentRowChanged, this, &MainWindow::onNavigationChanged);
    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) {
        applyThemeIcons();
        updateSidebarWidth();
        });

    applyThemeIcons();
    updateSidebarWidth();
}

void MainWindow::setupTopHeader() {
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("Header"));
    header->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* layout = new QHBoxLayout(header);
    layout->setContentsMargins(16, 10, 16, 10);
    layout->setSpacing(12);

    headerLogoLabel_ = new QLabel(header);
    headerLogoLabel_->setFixedSize(28, 28);
    headerLogoLabel_->setAlignment(Qt::AlignCenter);
    layout->addWidget(headerLogoLabel_);

    auto* brandLabel = new QLabel(
        QString::fromUtf8(branding::kStudioName.data(), static_cast<int>(branding::kStudioName.size())),
        header);
    brandLabel->setProperty("role", QStringLiteral("h2"));
    layout->addWidget(brandLabel);

    headerSectionLabel_ = new QLabel(header);
    headerSectionLabel_->setProperty("role", QStringLiteral("caption"));
    layout->addWidget(headerSectionLabel_);

    layout->addStretch(1);

    themeToggle_ = new ThemeToggleButton(themeManager_, header);
    layout->addWidget(themeToggle_);

    headerLoginBtn_ = new QPushButton(QString::fromUtf8("Войти"), header);
    headerLoginBtn_->setProperty("variant", QStringLiteral("primary"));
    connect(headerLoginBtn_, &QPushButton::clicked, this, &MainWindow::onHeaderLoginClicked);
    layout->addWidget(headerLoginBtn_);

    userChip_ = new UserChip(QString(), QString(), themeManager_, header);
    connect(userChip_, &UserChip::profileRequested, this, &MainWindow::onProfileAction);
    connect(userChip_, &UserChip::aboutRequested, this, &MainWindow::onAboutAction);
    connect(userChip_, &UserChip::logoutRequested, this, &MainWindow::onLogoutAction);
    userChip_->hide();
    layout->addWidget(userChip_);
}

QString MainWindow::iconNameForSection(const QString& title) {
    if (title == QString::fromUtf8("О студии") || title == QString::fromUtf8("Главная")) {
        return QStringLiteral("home");
    }
    if (title == QString::fromUtf8("Календарь") || title == QString::fromUtf8("Моё расписание")) {
        return QStringLiteral("calendar");
    }
    if (title == QString::fromUtf8("Заявки") || title == QString::fromUtf8("Мои заявки")) {
        return QStringLiteral("inbox");
    }
    if (title == QString::fromUtf8("Проекты") || title == QString::fromUtf8("Мои проекты")) {
        return QStringLiteral("folder");
    }
    if (title == QString::fromUtf8("Треки") || title == QString::fromUtf8("Мои треки")) {
        return QStringLiteral("music");
    }
    if (title == QString::fromUtf8("Услуги и цены") ||
        title == QString::fromUtf8("Залы и оборудование") ||
        title == QString::fromUtf8("Оборудование")) {
        return QStringLiteral("sliders");
    }
    if (title == QString::fromUtf8("Команда") || title == QString::fromUtf8("Клиенты и персонал")) {
        return QStringLiteral("users");
    }
    if (title == QString::fromUtf8("Контакты")) {
        return QStringLiteral("map-pin");
    }
    if (title == QString::fromUtf8("Пользователи")) {
        return QStringLiteral("shield");
    }
    if (title == QString::fromUtf8("Отчёты")) {
        return QStringLiteral("chart");
    }
    return QStringLiteral("home");
}

void MainWindow::applyThemeIcons() {
    if (headerLogoLabel_) {
        const QIcon logoIcon = Icons::get(QStringLiteral("logo"), themeManager_.color(QStringLiteral("accent")), 24);
        headerLogoLabel_->setPixmap(logoIcon.pixmap(24, 24));
    }

    if (headerLoginBtn_) {
        headerLoginBtn_->setIcon(Icons::get(QStringLiteral("user"), themeManager_.color(QStringLiteral("on_accent")), 16));
        headerLoginBtn_->setIconSize(QSize(16, 16));
    }

    if (!navList_) {
        return;
    }

    const int currentRow = navList_->currentRow();
    const QColor normalCol = themeManager_.color(QStringLiteral("text"));
    const QColor activeCol = themeManager_.color(QStringLiteral("on_accent"));

    for (int i = 0; i < navList_->count(); ++i) {
        QListWidgetItem* item = navList_->item(i);
        if (!item) {
            continue;
        }
        const QString iconName = iconNameForSection(item->text());
        const QColor col = (i == currentRow) ? activeCol : normalCol;
        item->setIcon(Icons::get(iconName, col, 18));
    }
}

void MainWindow::updateSidebarWidth() {
    if (!sidebar_ || !navList_) {
        return;
    }

    const QFontMetrics fm(navList_->font());
    int maxTextWidth = 0;
    for (int i = 0; i < navList_->count(); ++i) {
        const QListWidgetItem* item = navList_->item(i);
        if (!item) {
            continue;
        }
        maxTextWidth = std::max(maxTextWidth, fm.horizontalAdvance(item->text()));
    }

    constexpr int iconWidth = 18;
    constexpr int iconToTextSpacing = 12;
    constexpr int itemHorizontalPadding = 24;
    constexpr int listHorizontalPadding = 16;
    constexpr int safetyMargin = 16;

    const int sidebarWidth = std::max(
        180,
        maxTextWidth + iconWidth + iconToTextSpacing + itemHorizontalPadding + listHorizontalPadding + safetyMargin);

    sidebar_->setMinimumWidth(sidebarWidth);

    if (splitter_) {
        const int totalWidth = std::max(width(), minimumWidth());
        const int contentWidth = std::max(200, totalWidth - sidebarWidth);
        splitter_->setSizes({ sidebarWidth, contentWidth });
    }
}

void MainWindow::clearPages() {
    if (navList_) {
        navList_->clear();
    }
    if (stack_) {
        while (stack_->count() > 0) {
            QWidget* w = stack_->widget(0);
            stack_->removeWidget(w);
            w->hide();
            w->deleteLater();
        }
    }
    dashboardPage_ = nullptr;
}

void MainWindow::appendPublicSectionsForClient() {
    auto addPublicSection = [this](const QString& title, QWidget* page) {
        auto* item = new QListWidgetItem(title, navList_);
        item->setToolTip(title);
        item->setIcon(Icons::get(iconNameForSection(title), themeManager_.color(QStringLiteral("text")), 18));
        stack_->addWidget(page);
        };

    auto* servicesPage = new ServicesPage(context_, themeManager_, stack_);
    servicesPage->refresh();
    addPublicSection(QString::fromUtf8("Услуги и цены"), servicesPage);

    auto* roomsPage = new RoomsPage(context_, themeManager_, stack_);
    roomsPage->refresh();
    addPublicSection(QString::fromUtf8("Залы и оборудование"), roomsPage);

    addPublicSection(QString::fromUtf8("Контакты"), new ContactsPage(themeManager_, stack_));
}

void MainWindow::showGuestMode() {
    guestMode_ = true;
    clearPages();

    userChip_->hide();
    headerLoginBtn_->show();

    auto addGuestSection = [this](const QString& title, QWidget* page) {
        auto* item = new QListWidgetItem(title, navList_);
        item->setToolTip(title);
        item->setIcon(Icons::get(iconNameForSection(title), themeManager_.color(QStringLiteral("text")), 18));
        stack_->addWidget(page);
        };

    auto* homePage = new PublicHomePage(context_, themeManager_, stack_);
    homePage->refresh();
    connect(homePage, &PublicHomePage::loginRequested, this, &MainWindow::loginRequested);
    addGuestSection(QString::fromUtf8("О студии"), homePage);

    auto* servicesPage = new ServicesPage(context_, themeManager_, stack_);
    servicesPage->refresh();
    addGuestSection(QString::fromUtf8("Услуги и цены"), servicesPage);

    auto* roomsPage = new RoomsPage(context_, themeManager_, stack_);
    roomsPage->refresh();
    addGuestSection(QString::fromUtf8("Залы и оборудование"), roomsPage);

    auto* teamPage = new TeamPage(context_, themeManager_, stack_);
    teamPage->refresh();
    addGuestSection(QString::fromUtf8("Команда"), teamPage);

    addGuestSection(QString::fromUtf8("Контакты"), new ContactsPage(themeManager_, stack_));

    navList_->setCurrentRow(0);
    applyThemeIcons();
    updateSidebarWidth();
}

void MainWindow::rebuildForCurrentUser() {
    const User* user = context_.auth().currentUser();
    if (!user) {
        showGuestMode();
        return;
    }

    guestMode_ = false;
    clearPages();

    headerLoginBtn_->hide();
    userChip_->show();

    const Role role = user->getRole();
    const QString display = context_.currentUserDisplayName();
    const QString roleText = QString::fromUtf8(roleLabel(role).c_str());

    userChip_->setUserInfo(display, roleText);

    auto addSection = [this](const QString& title, QWidget* page) {
        auto* item = new QListWidgetItem(title, navList_);
        item->setToolTip(title);
        item->setIcon(Icons::get(iconNameForSection(title), themeManager_.color(QStringLiteral("text")), 18));
        stack_->addWidget(page);
        };

    dashboardPage_ = new DashboardPage(context_, themeManager_, stack_);
    dashboardPage_->refresh();
    addSection(QString::fromUtf8("Главная"), dashboardPage_);

    if (can(role, Permission::ViewAllSchedule) && role == Role::ADMIN) {
        addSection(QString::fromUtf8("Календарь"),
            new PlaceholderPage(QString::fromUtf8("Календарь"), 5, themeManager_, stack_));
    }
    else if (can(role, Permission::ViewOwnSchedule) && role == Role::ENGINEER) {
        addSection(QString::fromUtf8("Моё расписание"),
            new PlaceholderPage(QString::fromUtf8("Моё расписание"), 5, themeManager_, stack_));
    }

    if (can(role, Permission::RequestBooking)) {
        const QString reqTitle = (role == Role::ADMIN) ? QString::fromUtf8("Заявки") : QString::fromUtf8("Мои заявки");
        addSection(reqTitle, new PlaceholderPage(reqTitle, 4, themeManager_, stack_));
    }

    if (can(role, Permission::ManageProjects) || can(role, Permission::ViewOwnProjects)) {
        const QString projTitle = (role == Role::CLIENT) ? QString::fromUtf8("Мои проекты") : QString::fromUtf8("Проекты");
        addSection(projTitle, new PlaceholderPage(projTitle, 6, themeManager_, stack_));
    }

    if (can(role, Permission::ListenAllTracks) || can(role, Permission::ListenOwnTracks)) {
        const QString trackTitle = (role == Role::CLIENT) ? QString::fromUtf8("Мои треки") : QString::fromUtf8("Треки");
        addSection(trackTitle, new PlaceholderPage(trackTitle, 7, themeManager_, stack_));
    }

    if (can(role, Permission::ManageEquipment) || can(role, Permission::ReportEquipmentState)) {
        addSection(QString::fromUtf8("Оборудование"),
            new PlaceholderPage(QString::fromUtf8("Оборудование"), 6, themeManager_, stack_));
    }

    if (can(role, Permission::ManageClients) || can(role, Permission::ManageStaff)) {
        addSection(QString::fromUtf8("Клиенты и персонал"),
            new PlaceholderPage(QString::fromUtf8("Клиенты и персонал"), 6, themeManager_, stack_));
    }

    if (can(role, Permission::ManageUsers)) {
        addSection(QString::fromUtf8("Пользователи"),
            new PlaceholderPage(QString::fromUtf8("Пользователи"), 6, themeManager_, stack_));
    }

    if (can(role, Permission::ViewReports)) {
        addSection(QString::fromUtf8("Отчёты"),
            new PlaceholderPage(QString::fromUtf8("Отчёты"), 9, themeManager_, stack_));
    }

    if (role == Role::CLIENT) {
        appendPublicSectionsForClient();
    }

    navList_->setCurrentRow(0);
    applyThemeIcons();
    updateSidebarWidth();
}

void MainWindow::onHeaderLoginClicked() {
    emit loginRequested(Role::CLIENT);
}

void MainWindow::onNavigationChanged(int row) {
    if (row < 0 || row >= stack_->count()) {
        return;
    }
    stack_->setCurrentIndex(row);
    if (QListWidgetItem* item = navList_->item(row)) {
        headerSectionLabel_->setText(item->text());
    }
    if (row == 0 && dashboardPage_) {
        dashboardPage_->refresh();
    }
    applyThemeIcons();
}

void MainWindow::onProfileAction() {
    const User* user = context_.auth().currentUser();
    if (!user) {
        return;
    }

    QString info = QString::fromUtf8("Логин: %1\nРоль: %2")
        .arg(QString::fromStdString(user->getLogin()))
        .arg(QString::fromUtf8(roleLabel(user->getRole()).c_str()));

    if (user->getRole() == Role::CLIENT) {
        if (const Client* c = context_.studio().clients().find(user->getLinkedPersonId())) {
            info += QString::fromUtf8("\nФИО: %1\nГруппа/артист: %2\nEmail: %3\nТелефон: %4\nСкидка: %5%")
                .arg(QString::fromStdString(c->getName()))
                .arg(QString::fromStdString(c->getBandName()))
                .arg(QString::fromStdString(c->getEmail()))
                .arg(QString::fromStdString(c->getPhone()))
                .arg(c->getDiscountPercent(), 0, 'f', 1);
        }
    }
    else if (user->getRole() == Role::ENGINEER) {
        if (const SoundEngineer* e = context_.studio().engineers().find(user->getLinkedPersonId())) {
            info += QString::fromUtf8("\nФИО: %1\nСпециализация: %2\nEmail: %3\nТелефон: %4\nСтаж: %5 л.")
                .arg(QString::fromStdString(e->getName()))
                .arg(QString::fromStdString(e->getSpecialization()))
                .arg(QString::fromStdString(e->getEmail()))
                .arg(QString::fromStdString(e->getPhone()))
                .arg(e->getExperienceYears());
        }
    }

    QMessageBox box(this);
    box.setWindowTitle(QString::fromUtf8("Профиль пользователя"));
    box.setText(info);
    box.setIconPixmap(Icons::get(QStringLiteral("user"), themeManager_.color(QStringLiteral("accent")), 32).pixmap(32, 32));
    box.exec();
}

void MainWindow::onLogoutAction() {
    try {
        context_.save();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(this, QString::fromUtf8("Предупреждение при сохранении"), QString::fromUtf8(e.what()));
    }
    context_.auth().logout();
    showGuestMode();
}

void MainWindow::onAboutAction() {
    const QString studioName = QString::fromUtf8(branding::kStudioName.data(),
        static_cast<int>(branding::kStudioName.size()));
    const QString appSubtitle = QString::fromUtf8(branding::kAppSubtitle.data(),
        static_cast<int>(branding::kAppSubtitle.size()));
    const QString tagline = QString::fromUtf8(branding::kStudioTagline.data(),
        static_cast<int>(branding::kStudioTagline.size()));

    QMessageBox box(this);
    box.setWindowTitle(QString::fromUtf8("О программе — %1").arg(studioName));
    box.setText(QString::fromUtf8("%1 — %2\n%3").arg(studioName, appSubtitle, tagline));
    box.setIconPixmap(Icons::get(QStringLiteral("logo"), themeManager_.color(QStringLiteral("accent")), 32).pixmap(32, 32));
    box.exec();
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!guestMode_) {
        try {
            context_.save();
        }
        catch (const StudioException& e) {
            const auto answer = QMessageBox::question(
                this,
                QString::fromUtf8("Ошибка сохранения"),
                QString::fromUtf8("Не удалось сохранить данные:\n%1\n\nЗакрыть приложение без сохранения?")
                .arg(QString::fromUtf8(e.what())),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
            if (answer != QMessageBox::Yes) {
                event->ignore();
                return;
            }
        }
    }
    event->accept();
}