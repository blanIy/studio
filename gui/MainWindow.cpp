#include "MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSizePolicy>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>

#include "AppContext.h"
#include "DashboardPage.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Person.h"
#include "PlaceholderPage.h"
#include "User.h"

MainWindow::MainWindow(AppContext& context, QWidget* parent)
    : QMainWindow(parent), context_(context) {
    setWindowTitle(QString::fromUtf8("Информационная система студии звукозаписи"));
    setMinimumSize(1024, 600);

    setupMenus();

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    setCentralWidget(splitter);

    navList_ = new QListWidget(splitter);
    navList_->setObjectName(QStringLiteral("NavList"));
    navList_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    splitter->addWidget(navList_);

    stack_ = new QStackedWidget(splitter);
    stack_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    splitter->addWidget(stack_);

    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 4);

    userStatusLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(userStatusLabel_);

    connect(navList_, &QListWidget::currentRowChanged, this, &MainWindow::onNavigationChanged);
}

void MainWindow::setupMenus() {
    QMenu* accountMenu = menuBar()->addMenu(QString::fromUtf8("Учётная запись"));

    auto* profileAct = new QAction(QString::fromUtf8("Профиль"), this);
    connect(profileAct, &QAction::triggered, this, &MainWindow::onProfileAction);
    accountMenu->addAction(profileAct);

    accountMenu->addSeparator();

    auto* logoutAct = new QAction(QString::fromUtf8("Выйти"), this);
    connect(logoutAct, &QAction::triggered, this, &MainWindow::onLogoutAction);
    accountMenu->addAction(logoutAct);

    QMenu* helpMenu = menuBar()->addMenu(QString::fromUtf8("Справка"));
    auto* aboutAct = new QAction(QString::fromUtf8("О программе"), this);
    connect(aboutAct, &QAction::triggered, this, &MainWindow::onAboutAction);
    helpMenu->addAction(aboutAct);
}

void MainWindow::clearPages() {
    navList_->clear();
    while (stack_->count() > 0) {
        QWidget* w = stack_->widget(0);
        stack_->removeWidget(w);
        w->deleteLater();
    }
    dashboardPage_ = nullptr;
}

void MainWindow::rebuildForCurrentUser() {
    loggingOut_ = false;
    clearPages();

    const User* user = context_.auth().currentUser();
    if (!user) return;

    const Role role = user->getRole();
    const QString display = context_.currentUserDisplayName();
    const QString roleText = QString::fromUtf8(roleLabel(role).c_str());

    userStatusLabel_->setText(QString::fromUtf8("Пользователь: %1 (%2) | Роль: %3")
        .arg(display)
        .arg(QString::fromStdString(user->getLogin()))
        .arg(roleText));

    auto addSection = [this](const QString& title, QWidget* page) {
        navList_->addItem(title);
        stack_->addWidget(page);
        };

    dashboardPage_ = new DashboardPage(context_, stack_);
    dashboardPage_->refresh();
    addSection(QString::fromUtf8("Главная"), dashboardPage_);

    if (can(role, Permission::ViewAllSchedule) && role == Role::ADMIN) {
        addSection(QString::fromUtf8("Календарь"), new PlaceholderPage(QString::fromUtf8("Календарь"), 5, stack_));
    }
    else if (can(role, Permission::ViewOwnSchedule) && role == Role::ENGINEER) {
        addSection(QString::fromUtf8("Моё расписание"), new PlaceholderPage(QString::fromUtf8("Моё расписание"), 5, stack_));
    }

    if (can(role, Permission::RequestBooking)) {
        const QString reqTitle = (role == Role::ADMIN) ? QString::fromUtf8("Заявки") : QString::fromUtf8("Мои заявки");
        addSection(reqTitle, new PlaceholderPage(reqTitle, 4, stack_));
    }

    if (can(role, Permission::ManageProjects) || can(role, Permission::ViewOwnProjects)) {
        const QString projTitle = (role == Role::CLIENT) ? QString::fromUtf8("Мои проекты") : QString::fromUtf8("Проекты");
        addSection(projTitle, new PlaceholderPage(projTitle, 6, stack_));
    }

    if (can(role, Permission::ListenAllTracks) || can(role, Permission::ListenOwnTracks)) {
        const QString trackTitle = (role == Role::CLIENT) ? QString::fromUtf8("Мои треки") : QString::fromUtf8("Треки");
        addSection(trackTitle, new PlaceholderPage(trackTitle, 7, stack_));
    }

    if (can(role, Permission::ManageEquipment) || can(role, Permission::ReportEquipmentState)) {
        addSection(QString::fromUtf8("Оборудование"), new PlaceholderPage(QString::fromUtf8("Оборудование"), 6, stack_));
    }

    if (can(role, Permission::ManageClients) || can(role, Permission::ManageStaff)) {
        addSection(QString::fromUtf8("Клиенты и персонал"), new PlaceholderPage(QString::fromUtf8("Клиенты и персонал"), 6, stack_));
    }

    if (can(role, Permission::ManageUsers)) {
        addSection(QString::fromUtf8("Пользователи"), new PlaceholderPage(QString::fromUtf8("Пользователи"), 6, stack_));
    }

    if (can(role, Permission::ViewReports)) {
        addSection(QString::fromUtf8("Отчёты"), new PlaceholderPage(QString::fromUtf8("Отчёты"), 9, stack_));
    }

    navList_->setCurrentRow(0);
}

void MainWindow::onNavigationChanged(int row) {
    if (row < 0 || row >= stack_->count()) return;
    stack_->setCurrentIndex(row);
    if (row == 0 && dashboardPage_) {
        dashboardPage_->refresh();
    }
}

void MainWindow::onProfileAction() {
    const User* user = context_.auth().currentUser();
    if (!user) return;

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

    QMessageBox::information(this, QString::fromUtf8("Профиль пользователя"), info);
}

void MainWindow::onLogoutAction() {
    try {
        context_.save();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(this, QString::fromUtf8("Предупреждение при сохранении"), QString::fromUtf8(e.what()));
    }
    context_.auth().logout();
    loggingOut_ = true;
    emit logoutRequested();
}

void MainWindow::onAboutAction() {
    QMessageBox::information(
        this,
        QString::fromUtf8("О программе"),
        QString::fromUtf8("Информационная система управления звукозаписывающей студией\n"
            "Курсовой проект (C++20 / Qt 6 Widgets)"));
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (!loggingOut_) {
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