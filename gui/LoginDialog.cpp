#include "LoginDialog.h"

#include <memory>
#include <QButtonGroup>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "Exceptions.h"
#include "Icons.h"
#include "PasswordField.h"
#include "RegisterDialog.h"
#include "ThemeManager.h"

namespace {

    int roleToId(Role r) {
        switch (r) {
            using enum Role;
        case ADMIN:
            return 0;
        case ENGINEER:
            return 1;
        case CLIENT:
            return 2;
        }
        return 2;
    }

    Role idToRole(int id) {
        switch (id) {
            using enum Role;
        case 0:
            return ADMIN;
        case 1:
            return ENGINEER;
        case 2:
        default:
            return CLIENT;
        }
    }

}

LoginDialog::LoginDialog(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QDialog(parent), context_(context), themeManager_(themeManager) {
    const QString studioName = QString::fromUtf8(branding::kStudioName.data(),
        static_cast<int>(branding::kStudioName.size()));
    setWindowTitle(QString::fromUtf8("Вход в систему — %1").arg(studioName));
    setMinimumSize(440, 520);
    setModal(true);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);

    auto* scrollContent = new QWidget(scrollArea);
    scrollContent->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrollArea->setWidget(scrollContent);

    auto* outerLayout = new QVBoxLayout(scrollContent);
    outerLayout->setContentsMargins(4, 4, 4, 4);
    outerLayout->setSpacing(12);
    outerLayout->addStretch(1);

    auto* card = new QFrame(scrollContent);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    outerLayout->addWidget(card);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 20, 20, 20);
    cardLayout->setSpacing(12);

    auto* titleLabel = new QLabel(QString::fromUtf8("Вход в систему"), card);
    titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    titleLabel->setProperty("role", QStringLiteral("h2"));
    cardLayout->addWidget(titleLabel);

    auto* subtitleLabel = new QLabel(QString::fromUtf8("Выберите роль и введите учётные данные"), card);
    subtitleLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    subtitleLabel->setWordWrap(true);
    cardLayout->addWidget(subtitleLabel);

    roleGroup_ = new QButtonGroup(card);
    roleGroup_->setExclusive(true);

    auto tabsLayoutOwner = std::make_unique<QHBoxLayout>();
    auto* tabsLayout = tabsLayoutOwner.get();
    tabsLayout->setSpacing(8);

    adminTab_ = new QPushButton(QString::fromUtf8("Администратор"), card);
    adminTab_->setCheckable(true);
    adminTab_->setProperty("roleTab", true);
    adminTab_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    roleGroup_->addButton(adminTab_, 0);
    tabsLayout->addWidget(adminTab_);

    engineerTab_ = new QPushButton(QString::fromUtf8("Звукорежиссёр"), card);
    engineerTab_->setCheckable(true);
    engineerTab_->setProperty("roleTab", true);
    engineerTab_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    roleGroup_->addButton(engineerTab_, 1);
    tabsLayout->addWidget(engineerTab_);

    clientTab_ = new QPushButton(QString::fromUtf8("Клиент"), card);
    clientTab_->setCheckable(true);
    clientTab_->setProperty("roleTab", true);
    clientTab_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    roleGroup_->addButton(clientTab_, 2);
    tabsLayout->addWidget(clientTab_);

    cardLayout->addLayout(tabsLayoutOwner.release());

    roleHintLabel_ = new QLabel(card);
    roleHintLabel_->setProperty("role", QStringLiteral("caption"));
    roleHintLabel_->setWordWrap(true);
    cardLayout->addWidget(roleHintLabel_);

    credentialsContainer_ = new QWidget(card);
    credentialsContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* credLayout = new QVBoxLayout(credentialsContainer_);
    credLayout->setContentsMargins(0, 0, 0, 0);
    credLayout->setSpacing(12);
    cardLayout->addWidget(credentialsContainer_);

    auto formLayoutOwner = std::make_unique<QFormLayout>();
    auto* formLayout = formLayoutOwner.get();
    formLayout->setSpacing(10);
    formLayout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    credLayout->addLayout(formLayoutOwner.release());

    loginEdit_ = new QLineEdit(credentialsContainer_);
    loginEdit_->setPlaceholderText(QString::fromUtf8("Введите логин или email"));
    loginEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Логин или email:"), loginEdit_);

    passwordEdit_ = new PasswordField(themeManager_, credentialsContainer_);
    passwordEdit_->setPlaceholderText(QString::fromUtf8("Введите пароль"));
    passwordEdit_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    formLayout->addRow(QString::fromUtf8("Пароль:"), passwordEdit_);

    auto actionRowOwner = std::make_unique<QHBoxLayout>();
    auto* actionRow = actionRowOwner.get();
    actionRow->setSpacing(10);

    loginBtn_ = new QPushButton(QString::fromUtf8("Войти"), credentialsContainer_);
    loginBtn_->setDefault(true);
    loginBtn_->setProperty("variant", QStringLiteral("primary"));
    loginBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    actionRow->addWidget(loginBtn_, 1);

    registerBtn_ = new QPushButton(QString::fromUtf8("Регистрация"), credentialsContainer_);
    registerBtn_->setProperty("variant", QStringLiteral("secondary"));
    registerBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    actionRow->addWidget(registerBtn_, 1);

    credLayout->addLayout(actionRowOwner.release());

    bootstrapContainer_ = new QFrame(card);
    bootstrapContainer_->setObjectName(QStringLiteral("CardFrame"));
    bootstrapContainer_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* bootLayout = new QVBoxLayout(bootstrapContainer_);
    bootLayout->setContentsMargins(14, 14, 14, 14);
    bootLayout->setSpacing(10);

    bootstrapInfoLabel_ = new QLabel(QString::fromUtf8("Администратор ещё не создан"), bootstrapContainer_);
    bootstrapInfoLabel_->setWordWrap(true);
    bootLayout->addWidget(bootstrapInfoLabel_);

    bootstrapBtn_ = new QPushButton(QString::fromUtf8("Создать администратора"), bootstrapContainer_);
    bootstrapBtn_->setProperty("variant", QStringLiteral("primary"));
    bootstrapBtn_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    bootLayout->addWidget(bootstrapBtn_);

    bootstrapContainer_->hide();
    cardLayout->addWidget(bootstrapContainer_);

    statusLabel_ = new QLabel(card);
    statusLabel_->setWordWrap(true);
    statusLabel_->hide();
    cardLayout->addWidget(statusLabel_);

    outerLayout->addStretch(1);

    clientTab_->setChecked(true);

    connect(roleGroup_, &QButtonGroup::idClicked, this, &LoginDialog::onRoleChanged);
    connect(loginBtn_, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
    connect(registerBtn_, &QPushButton::clicked, this, &LoginDialog::onRegisterClicked);
    connect(bootstrapBtn_, &QPushButton::clicked, this, &LoginDialog::onBootstrapClicked);
    connect(loginEdit_, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);
    connect(passwordEdit_, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);
    connect(&themeManager_, &ThemeManager::themeChanged, this, &LoginDialog::applyThemeIcons);

    applyThemeIcons();
    refreshRoleUi();
}

void LoginDialog::setInitialRole(Role role) {
    const int id = roleToId(role);
    if (QAbstractButton* btn = roleGroup_->button(id)) {
        btn->setChecked(true);
    }
    passwordEdit_->clear();
    statusLabel_->clear();
    statusLabel_->hide();
    refreshRoleUi();

    if (credentialsContainer_->isVisible()) {
        if (loginEdit_->text().trimmed().isEmpty()) {
            loginEdit_->setFocus();
        }
        else {
            passwordEdit_->setFocus();
        }
    }
}

Role LoginDialog::selectedRole() const {
    return idToRole(roleGroup_->checkedId());
}

void LoginDialog::onRoleChanged(int) {
    statusLabel_->clear();
    statusLabel_->hide();
    refreshRoleUi();
}

void LoginDialog::applyThemeIcons() {
    const QColor normalCol = themeManager_.color(QStringLiteral("text"));
    const QColor activeCol = themeManager_.color(QStringLiteral("on_accent"));

    adminTab_->setIcon(Icons::get(QStringLiteral("shield"), adminTab_->isChecked() ? activeCol : normalCol, 18));
    engineerTab_->setIcon(Icons::get(QStringLiteral("mic"), engineerTab_->isChecked() ? activeCol : normalCol, 18));
    clientTab_->setIcon(Icons::get(QStringLiteral("user"), clientTab_->isChecked() ? activeCol : normalCol, 18));

    for (QAbstractButton* b : roleGroup_->buttons()) {
        b->style()->unpolish(b);
        b->style()->polish(b);
    }
}

void LoginDialog::refreshRoleUi() {
    applyThemeIcons();

    const Role role = selectedRole();
    if (role == Role::ADMIN) {
        roleHintLabel_->setText(
            QString::fromUtf8("Для сотрудников студии: управление расписанием, заявками, клиентами и отчётами"));
        registerBtn_->hide();

        const bool needBoot = context_.auth().needsBootstrap();
        credentialsContainer_->setVisible(!needBoot);
        bootstrapContainer_->setVisible(needBoot);
    }
    else if (role == Role::ENGINEER) {
        roleHintLabel_->setText(
            QString::fromUtf8("Ваше расписание, проекты, треки и состояние оборудования. Учётные записи создаёт администратор"));
        registerBtn_->hide();
        credentialsContainer_->setVisible(true);
        bootstrapContainer_->hide();
    }
    else {
        roleHintLabel_->setText(
            QString::fromUtf8("Заявки на запись, ваши проекты и треки"));
        registerBtn_->show();
        credentialsContainer_->setVisible(true);
        bootstrapContainer_->hide();
    }
}

void LoginDialog::showError(const QString& text) {
    statusLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
    statusLabel_->setText(text);
    statusLabel_->show();
}

void LoginDialog::showInfo(const QString& text) {
    statusLabel_->setObjectName(QStringLiteral("SuccessLabel"));
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
    statusLabel_->setText(text);
    statusLabel_->show();
}

void LoginDialog::onLoginClicked() {
    const QString loginText = loginEdit_->text().trimmed();
    const QString passText = passwordEdit_->text();

    if (loginText.isEmpty() || passText.isEmpty()) {
        showError(QString::fromUtf8("Заполните поля «Логин или email» и «Пароль»."));
        return;
    }

    try {
        context_.auth().login(loginText.toStdString(), passText.toStdString(), context_.now());

        const User* loggedUser = context_.auth().currentUser();
        const Role actualRole = loggedUser ? loggedUser->getRole() : Role::CLIENT;
        if (const Role expectedRole = selectedRole(); actualRole != expectedRole) {
            context_.auth().logout();
            const QString actualLabel = QString::fromUtf8(roleLabel(actualRole).c_str());
            showError(QString::fromUtf8("Эта учётная запись относится к роли «%1». Выберите вкладку «%1».")
                .arg(actualLabel));
            return;
        }

        statusLabel_->hide();
        passwordEdit_->clear();
        accept();
    }
    catch (const AccountLockedException& e) {
        context_.saveQuietly();
        showError(QString::fromUtf8(e.what()));
    }
    catch (const AuthenticationException& e) {
        context_.saveQuietly();
        showError(QString::fromUtf8(e.what()));
    }
    catch (const StudioException& e) {
        context_.saveQuietly();
        showError(QString::fromUtf8(e.what()));
    }
    catch (const std::exception& e) {
        context_.saveQuietly();
        showError(QString::fromUtf8(e.what()));
    }
}

void LoginDialog::onRegisterClicked() {
    RegisterDialog dialog(context_, themeManager_, false, this);
    if (dialog.exec() == QDialog::Accepted) {
        loginEdit_->setText(dialog.createdLogin());
        passwordEdit_->clear();
        passwordEdit_->setFocus();
        showInfo(QString::fromUtf8("Регистрация выполнена. Введите пароль для входа."));
    }
}

void LoginDialog::onBootstrapClicked() {
    RegisterDialog dialog(context_, themeManager_, true, this);
    if (dialog.exec() == QDialog::Accepted) {
        loginEdit_->setText(dialog.createdLogin());
        passwordEdit_->clear();
        refreshRoleUi();
        passwordEdit_->setFocus();
        showInfo(QString::fromUtf8("Администратор создан. Введите пароль для входа."));
    }
}