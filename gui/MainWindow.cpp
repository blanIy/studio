#include "MainWindow.h"

#include <memory>
#include <algorithm>

#include <QCloseEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QVariantAnimation>

#include "AppContext.h"
#include "Branding.h"
#include "CalendarPage.h"
#include "CatalogAdminPage.h"
#include "CatalogPage.h"
#include "ContactsPage.h"
#include "DashboardPage.h"
#include "EquipmentPage.h"
#include "Format.h"
#include "Icons.h"
#include "MyBookingsPage.h"
#include "NotificationBell.h"
#include "NotificationsPage.h"
#include "OrdersAdminPage.h"
#include "OrdersHistoryPage.h"
#include "AuditPage.h"
#include "PageBase.h"
#include "PayrollPage.h"
#include "ProjectsPage.h"
#include "PublicHomePage.h"
#include "PurchasesPage.h"
#include "ReportsPage.h"
#include "RoomsPage.h"
#include "StaffPage.h"
#include "TabHostPage.h"
#include "TasksPage.h"
#include "TeamPage.h"
#include "ThemeManager.h"
#include "ThemeToggleButton.h"
#include "TracksPage.h"
#include "UserChip.h"
#include "UsersPage.h"

namespace {

constexpr int kMinSidebarWidth = 240;
constexpr int kSidebarAnimationMs = 220;
const QString kIconRole = QStringLiteral("iconName");

QString brand() {
    return QString::fromUtf8(branding::kStudioName.data(), static_cast<int>(branding::kStudioName.size()));
}

}  // namespace

MainWindow::MainWindow(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QMainWindow(parent), context_(context), themeManager_(themeManager) {
    setObjectName(QStringLiteral("RootWindow"));
    setWindowTitle(QString::fromUtf8("%1 — %2").arg(brand(), QString::fromUtf8(branding::kAppSubtitle.data(), static_cast<int>(branding::kAppSubtitle.size()))));
    setMinimumSize(1024, 600);

    auto* central = new QWidget(this);
    setCentralWidget(central);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    setupTopHeader();
    rootLayout->addWidget(header_.headerLogoLabel_->parentWidget());

    auto bodyOwner = std::make_unique<QHBoxLayout>();
    auto* body = bodyOwner.get();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);

    sidebar_ = new QWidget(central);
    sidebar_->setObjectName(QStringLiteral("Sidebar"));
    auto* sl = new QVBoxLayout(sidebar_);
    sl->setContentsMargins(0, 0, 0, 0);
    navTree_ = new QTreeWidget(sidebar_);
    navTree_->setObjectName(QStringLiteral("NavTree"));
    navTree_->setHeaderHidden(true);
    navTree_->setIconSize(QSize(18, 18));
    navTree_->setIndentation(18);
    navTree_->setRootIsDecorated(false);
    navTree_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    navTree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    navTree_->setFocusPolicy(Qt::NoFocus);
    sl->addWidget(navTree_);
    body->addWidget(sidebar_);

    stack_ = new QStackedWidget(central);
    body->addWidget(stack_, 1);
    rootLayout->addLayout(bodyOwner.release(), 1);

    sidebarAnim_ = new QVariantAnimation(this);
    sidebarAnim_->setDuration(kSidebarAnimationMs);
    sidebarAnim_->setEasingCurve(QEasingCurve::OutCubic);
    connect(sidebarAnim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { sidebar_->setFixedWidth(v.toInt()); });
    connect(sidebarAnim_, &QVariantAnimation::finished, this, [this]() { sidebar_->setVisible(sidebarOpen_); });
    sidebar_->setFixedWidth(0);
    sidebar_->hide();

    connect(header_.hamburger_, &QToolButton::clicked, this, [this]() { setSidebarOpen(!sidebarOpen_); });
    connect(navTree_, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem* item, int) {
        const QString key = item->data(0, Qt::UserRole).toString();
        if (item->childCount() > 0) item->setExpanded(!item->isExpanded());
        if (!key.isEmpty()) navigate(key);
    });
    connect(navTree_, &QTreeWidget::itemActivated, this, [this](const QTreeWidgetItem* item, int) {
        const QString key = item->data(0, Qt::UserRole).toString();
        if (!key.isEmpty()) navigate(key);
    });
    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) { applyThemeIcons(); });
    applyThemeIcons();
}

void MainWindow::setupTopHeader() {
    auto* header = new QWidget(this);
    header->setObjectName(QStringLiteral("Header"));
    auto* layout = new QHBoxLayout(header);
    layout->setContentsMargins(16, 10, 16, 10);
    layout->setSpacing(12);

    header_.hamburger_ = new QToolButton(header);
    header_.hamburger_->setObjectName(QStringLiteral("HamburgerButton"));
    header_.hamburger_->setToolTip(Format::ru("Меню"));
    header_.hamburger_->setCursor(Qt::PointingHandCursor);
    header_.hamburger_->setIconSize(QSize(20, 20));
    layout->addWidget(header_.hamburger_);

    header_.headerLogoLabel_ = new QLabel(header);
    header_.headerLogoLabel_->setFixedSize(28, 28);
    header_.headerLogoLabel_->setAlignment(Qt::AlignCenter);
    layout->addWidget(header_.headerLogoLabel_);

    auto* brandLabel = new QLabel(brand(), header);
    brandLabel->setProperty("role", QStringLiteral("h2"));
    layout->addWidget(brandLabel);

    header_.headerSectionLabel_ = new QLabel(header);
    header_.headerSectionLabel_->setProperty("role", QStringLiteral("caption"));
    layout->addWidget(header_.headerSectionLabel_);
    layout->addStretch(1);

    header_.bell_ = new NotificationBell(themeManager_, header);
    header_.bell_->hide();
    connect(header_.bell_, &QToolButton::clicked, this, [this]() { navigate(QStringLiteral("notifications")); });
    layout->addWidget(header_.bell_);

    header_.themeToggle_ = new ThemeToggleButton(themeManager_, header);
    layout->addWidget(header_.themeToggle_);

    header_.headerLoginBtn_ = new QPushButton(Format::ru("Войти"), header);
    header_.headerLoginBtn_->setProperty("variant", QStringLiteral("primary"));
    connect(header_.headerLoginBtn_, &QPushButton::clicked, this, &MainWindow::onHeaderLoginClicked);
    layout->addWidget(header_.headerLoginBtn_);

    header_.userChip_ = new UserChip(QString(), QString(), themeManager_, header);
    connect(header_.userChip_, &UserChip::profileRequested, this, &MainWindow::onProfileAction);
    connect(header_.userChip_, &UserChip::aboutRequested, this, &MainWindow::onAboutAction);
    connect(header_.userChip_, &UserChip::logoutRequested, this, &MainWindow::onLogoutAction);
    header_.userChip_->hide();
    layout->addWidget(header_.userChip_);
}

void MainWindow::applyThemeIcons() {
    header_.headerLogoLabel_->setPixmap(Icons::get(QStringLiteral("logo"), themeManager_.color(QStringLiteral("accent")), 24).pixmap(24, 24));
    header_.hamburger_->setIcon(Icons::get(QStringLiteral("menu"), themeManager_.color(QStringLiteral("text")), 20));
    header_.headerLoginBtn_->setIcon(Icons::get(QStringLiteral("user"), themeManager_.color(QStringLiteral("on_accent")), 16));
    header_.headerLoginBtn_->setIconSize(QSize(16, 16));

    const QTreeWidgetItem* current = navTree_->currentItem();
    for (auto it = items_.begin(); it != items_.end(); ++it) {
        QTreeWidgetItem* item = it.value();
        const bool active = item == current;
        item->setIcon(0, Icons::get(item->data(0, Qt::UserRole + 1).toString(), themeManager_.color(active ? QStringLiteral("on_accent") : QStringLiteral("text")), 18));
    }
}

void MainWindow::clearPages() {
    navTree_->clear();
    items_.clear();
    while (stack_->count() > 0) {
        QWidget* w = stack_->widget(0);
        stack_->removeWidget(w);
        w->hide();
        w->deleteLater();
    }
    pages_.clear();
    catalogPage_ = nullptr;
}

void MainWindow::addPage(const QString& key, QWidget* page) {
    stack_->addWidget(page);
    pages_.insert(key, page);
    if (auto* p = qobject_cast<PageBase*>(page)) {
        connect(p, &PageBase::dataChanged, this, &MainWindow::onDataChanged);
        connect(p, &PageBase::navigateRequested, this, [this](const QString& k) { navigate(k); });
        p->refresh();
    }
}

QTreeWidgetItem* MainWindow::addNavItem(const NavSpec& spec, QTreeWidgetItem* parent) {
    auto itemOwner = std::make_unique<QTreeWidgetItem>();
    auto* item = itemOwner.get();
    if (parent != nullptr) parent->addChild(itemOwner.release());
    else navTree_->addTopLevelItem(itemOwner.release());
    item->setText(0, spec.title);
    item->setToolTip(0, spec.title);
    item->setData(0, Qt::UserRole, spec.key);
    item->setData(0, Qt::UserRole + 1, spec.icon);
    item->setIcon(0, Icons::get(spec.icon, themeManager_.color(QStringLiteral("text")), 18));
    if (!spec.key.isEmpty()) items_.insert(spec.key, item);
    else items_.insert(QStringLiteral("group:") + spec.title, item);
    return item;
}

void MainWindow::addCatalogGroup() {
    catalogPage_ = new CatalogPage(context_, themeManager_, stack_);
    connect(catalogPage_, &CatalogPage::guestOrderRequested, this, &MainWindow::onGuestOrderRequested);
    addPage(QStringLiteral("catalog"), catalogPage_);
    QTreeWidgetItem* group = addNavItem({ QStringLiteral("catalog"), Format::ru("Каталог услуг"), QStringLiteral("sliders") });
    std::vector<const Service*> list;
    for (const auto& s : context_.studio().catalog().services())
        if (s->isSellable()) list.push_back(s.get());
    std::ranges::sort(list, [](const Service* a, const Service* b) { return a->getSortOrder() < b->getSortOrder(); });
    for (const Service* s : list)
        addNavItem({ QStringLiteral("catalog:%1").arg(s->getId()), Format::qs(s->getName()), QStringLiteral("music") }, group);
}

void MainWindow::finishMenu(const QString& firstKey) {
    updateSidebarWidth();
    navigate(firstKey);
    setSidebarOpen(true, false);
    applyThemeIcons();
}

void MainWindow::buildGuestMenu() {
    auto* home = new PublicHomePage(context_, themeManager_, stack_);
    connect(home, &PublicHomePage::loginRequested, this, &MainWindow::loginRequested);
    addPage(QStringLiteral("about"), home);
    addNavItem({ QStringLiteral("about"), Format::ru("О студии"), QStringLiteral("home") });
    addCatalogGroup();
    addPage(QStringLiteral("rooms"), new RoomsPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("rooms"), Format::ru("Залы и оборудование"), QStringLiteral("sliders") });
    addPage(QStringLiteral("team"), new TeamPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("team"), Format::ru("Команда"), QStringLiteral("users") });
    addPage(QStringLiteral("contacts"), new ContactsPage(themeManager_, stack_));
    addNavItem({ QStringLiteral("contacts"), Format::ru("Контакты"), QStringLiteral("map-pin") });
}

void MainWindow::buildClientMenu() {
    addPage(QStringLiteral("home"), new DashboardPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("home"), Format::ru("Главная"), QStringLiteral("home") });
    addCatalogGroup();
    addPage(QStringLiteral("purchases"), new PurchasesPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("purchases"), Format::ru("Мои покупки"), QStringLiteral("bag") });
    addPage(QStringLiteral("bookings"), new MyBookingsPage(context_, stack_));
    addNavItem({ QStringLiteral("bookings"), Format::ru("Мои записи"), QStringLiteral("calendar") });
    addPage(QStringLiteral("calendar"), new CalendarPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("calendar"), Format::ru("Календарь"), QStringLiteral("calendar") });
    addPage(QStringLiteral("orders"), new OrdersHistoryPage(context_, stack_));
    addNavItem({ QStringLiteral("orders"), Format::ru("Купленные услуги"), QStringLiteral("clipboard") });
    addPage(QStringLiteral("projects"), new ProjectsPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("projects"), Format::ru("Мои проекты"), QStringLiteral("folder") });
    addPage(QStringLiteral("tracks"), new TracksPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("tracks"), Format::ru("Мои треки"), QStringLiteral("music") });
    addPage(QStringLiteral("notifications"), new NotificationsPage(context_, stack_));
    addNavItem({ QStringLiteral("notifications"), Format::ru("Уведомления"), QStringLiteral("bell") });
    addPage(QStringLiteral("rooms"), new RoomsPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("rooms"), Format::ru("Залы и оборудование"), QStringLiteral("sliders") });
    addPage(QStringLiteral("contacts"), new ContactsPage(themeManager_, stack_));
    addNavItem({ QStringLiteral("contacts"), Format::ru("Контакты"), QStringLiteral("map-pin") });
}

void MainWindow::buildEngineerMenu() {
    addPage(QStringLiteral("home"), new DashboardPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("home"), Format::ru("Главная"), QStringLiteral("home") });
    addPage(QStringLiteral("calendar"), new CalendarPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("calendar"), Format::ru("Моё расписание"), QStringLiteral("calendar") });
    addPage(QStringLiteral("tasks"), new TasksPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("tasks"), Format::ru("Мои задания"), QStringLiteral("clipboard") });
    addPage(QStringLiteral("projects"), new ProjectsPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("projects"), Format::ru("Мои проекты"), QStringLiteral("folder") });
    addPage(QStringLiteral("tracks"), new TracksPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("tracks"), Format::ru("Мои треки"), QStringLiteral("music") });
    addPage(QStringLiteral("equipment"), new EquipmentPage(context_, themeManager_, false, stack_));
    addNavItem({ QStringLiteral("equipment"), Format::ru("Оборудование"), QStringLiteral("tool") });
    addPage(QStringLiteral("payroll"), new PayrollPage(context_, stack_));
    addNavItem({ QStringLiteral("payroll"), Format::ru("Мои начисления"), QStringLiteral("wallet") });
    addPage(QStringLiteral("notifications"), new NotificationsPage(context_, stack_));
    addNavItem({ QStringLiteral("notifications"), Format::ru("Уведомления"), QStringLiteral("bell") });
}

void MainWindow::buildAdminMenu() {
    addPage(QStringLiteral("home"), new DashboardPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("home"), Format::ru("Главная"), QStringLiteral("home") });
    addPage(QStringLiteral("calendar"), new CalendarPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("calendar"), Format::ru("Календарь"), QStringLiteral("calendar") });
    addPage(QStringLiteral("orders"), new OrdersAdminPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("orders"), Format::ru("Заказы"), QStringLiteral("clipboard") });
    addPage(QStringLiteral("catalogadmin"), new CatalogAdminPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("catalogadmin"), Format::ru("Каталог услуг"), QStringLiteral("sliders") });

    QTreeWidgetItem* manage = addNavItem({ QString(), Format::ru("Управление"), QStringLiteral("settings") });
    addPage(QStringLiteral("staff"), new StaffPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("staff"), Format::ru("Клиенты и персонал"), QStringLiteral("users") }, manage);
    addPage(QStringLiteral("equipmentadmin"), new EquipmentPage(context_, themeManager_, true, stack_));
    addNavItem({ QStringLiteral("equipmentadmin"), Format::ru("Залы и оборудование"), QStringLiteral("tool") }, manage);
    auto* pt = new TabHostPage(stack_);
    pt->addPage(new ProjectsPage(context_, themeManager_, pt), Format::ru("Проекты"));
    pt->addPage(new TracksPage(context_, themeManager_, pt), Format::ru("Треки"));
    addPage(QStringLiteral("projects"), pt);
    addNavItem({ QStringLiteral("projects"), Format::ru("Проекты и треки"), QStringLiteral("folder") }, manage);
    addPage(QStringLiteral("users"), new UsersPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("users"), Format::ru("Пользователи"), QStringLiteral("shield") }, manage);
    manage->setExpanded(true);

    addPage(QStringLiteral("reports"), new ReportsPage(context_, themeManager_, stack_));
    addNavItem({ QStringLiteral("reports"), Format::ru("Отчёты"), QStringLiteral("chart") });
    addPage(QStringLiteral("audit"), new AuditPage(context_, stack_));
    addNavItem({ QStringLiteral("audit"), Format::ru("Журнал действий"), QStringLiteral("file") });
    addPage(QStringLiteral("notifications"), new NotificationsPage(context_, stack_));
    addNavItem({ QStringLiteral("notifications"), Format::ru("Уведомления"), QStringLiteral("bell") });
}

void MainWindow::showGuestMode() {
    guestMode_ = true;
    context_.auth().logout();
    clearPages();
    header_.userChip_->hide();
    header_.bell_->hide();
    header_.headerLoginBtn_->show();
    buildGuestMenu();
    finishMenu(QStringLiteral("about"));
}

void MainWindow::rebuildForCurrentUser() {
    const User* user = context_.auth().currentUser();
    if (user == nullptr) {
        showGuestMode();
        return;
    }
    guestMode_ = false;
    context_.onLoggedIn();
    clearPages();
    header_.headerLoginBtn_->hide();
    header_.userChip_->show();
    header_.bell_->show();

    const Role role = user->getRole();
    header_.userChip_->setUserInfo(context_.currentUserDisplayName(), Format::roleName(role));
    switch (role) {
        using enum Role;
    case CLIENT: buildClientMenu(); break;
    case ENGINEER: buildEngineerMenu(); break;
    case ADMIN: buildAdminMenu(); break;
    }
    updateBell();
    finishMenu(QStringLiteral("home"));

    if (pendingServiceId_ != 0) {
        const int id = pendingServiceId_;
        pendingServiceId_ = 0;
        if (role == Role::CLIENT && catalogPage_ != nullptr) {
            navigate(QStringLiteral("catalog:%1").arg(id));
            QTimer::singleShot(0, this, [this, id]() { if (catalogPage_ != nullptr) catalogPage_->orderService(id); });
        }
    }
}

void MainWindow::navigate(const QString& key) {
    QString pageKey = key;
    int serviceId = 0;
    if (key.startsWith(QStringLiteral("catalog:"))) {
        serviceId = key.mid(8).toInt();
        pageKey = QStringLiteral("catalog");
    }
    QWidget* page = pages_.value(pageKey, nullptr);
    if (page == nullptr) return;
    stack_->setCurrentWidget(page);
    if (auto* p = qobject_cast<PageBase*>(page)) p->refresh();
    if (QTreeWidgetItem* item = items_.value(key, nullptr)) {
        navTree_->setCurrentItem(item);
        header_.headerSectionLabel_->setText(QStringLiteral("/  ") + item->text(0));
    }
    if (serviceId != 0 && catalogPage_ != nullptr) catalogPage_->scrollToService(serviceId);
    applyThemeIcons();
}

void MainWindow::setSidebarOpen(bool open, bool animate) {
    sidebarOpen_ = open;
    sidebarAnim_->stop();
    const int from = sidebar_->width();
    const int to = open ? sidebarWidth_ : 0;
    if (!animate) {
        sidebar_->setFixedWidth(to);
        sidebar_->setVisible(open);
        return;
    }
    sidebar_->show();
    sidebarAnim_->setStartValue(from);
    sidebarAnim_->setEndValue(to);
    sidebarAnim_->start();
}

void MainWindow::updateSidebarWidth() {
    const QFontMetrics fm(navTree_->font());
    int maxText = 0;
    for (auto it = items_.begin(); it != items_.end(); ++it) {
        const int indent = it.value()->parent() != nullptr ? navTree_->indentation() : 0;
        maxText = std::max(maxText, fm.horizontalAdvance(it.value()->text(0)) + indent);
    }
    sidebarWidth_ = std::max(kMinSidebarWidth, maxText + 18 + 12 + 24 + 16 + 24);
}

void MainWindow::updateBell() {
    if (!context_.loggedIn()) return;
    try {
        header_.bell_->setUnread(context_.notifications().unreadCount());
    }
    catch (const StudioException&) {
        header_.bell_->setUnread(0);
    }
}

void MainWindow::refreshPages() {
    for (auto it = pages_.begin(); it != pages_.end(); ++it)
        if (auto* p = qobject_cast<PageBase*>(it.value())) p->refresh();
}

void MainWindow::onDataChanged() {
    if (refreshing_) return;
    refreshing_ = true;
    if (!context_.saveQuietly()) {
        QMessageBox::warning(this, Format::ru("Сохранение"), Format::ru("Не удалось сохранить данные на диск. Проверьте доступ к папке программы."));
    }
    refreshPages();
    updateBell();
    refreshing_ = false;
}

void MainWindow::onGuestOrderRequested(int serviceId) {
    pendingServiceId_ = serviceId;
    emit loginRequested(Role::CLIENT);
}

void MainWindow::onHeaderLoginClicked() {
    emit loginRequested(Role::CLIENT);
}

void MainWindow::onProfileAction() {
    const User* user = context_.auth().currentUser();
    if (user == nullptr) return;
    QMessageBox::information(this, Format::ru("Профиль"),
                             Format::ru("%1\nРоль: %2\nЛогин: %3").arg(context_.currentUserDisplayName(), Format::roleName(user->getRole()), Format::qs(user->getLogin())));
}

void MainWindow::onLogoutAction() {
    context_.saveQuietly();
    showGuestMode();
}

void MainWindow::onAboutAction() {
    QMessageBox::information(this, Format::ru("О программе"),
                             Format::ru("%1\nУчебный проект: управление студией звукозаписи.\nДанные хранятся в файле рядом с программой.").arg(brand()));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    context_.saveQuietly();
    QMainWindow::closeEvent(event);
}
