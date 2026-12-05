#include "LoginWindow.h"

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
#include "Exceptions.h"
#include "RegisterDialog.h"

LoginWindow::LoginWindow(AppContext& context, QWidget* parent)
    : QWidget(parent), context_(context) {
    setWindowTitle(QString::fromUtf8("Вход в систему — Студия звукозаписи"));
    setMinimumSize(460, 360);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    scrollArea->setWidget(container);

    auto* outerLayout = new QVBoxLayout(container);
    outerLayout->setContentsMargins(24, 24, 24, 24);
    outerLayout->addStretch(1);

    auto* card = new QFrame(container);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    outerLayout->addWidget(card);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 24, 24, 24);
    cardLayout->setSpacing(12);

    auto* titleLabel = new QLabel(QString::fromUtf8("Студия звукозаписи"), card);
    titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    cardLayout->addWidget(titleLabel);

    auto* subtitleLabel = new QLabel(QString::fromUtf8("Выполните вход в учётную запись"), card);
    subtitleLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    cardLayout->addWidget(subtitleLabel);

    auto* formLayout = new QFormLayout();
    formLayout->setSpacing(10);
    cardLayout->addLayout(formLayout);

    loginEdit_ = new QLineEdit(card);
    loginEdit_->setPlaceholderText(QString::fromUtf8("Введите логин или email"));
    formLayout->addRow(QString::fromUtf8("Логин или email:"), loginEdit_);

    auto* passwordRow = new QHBoxLayout();
    passwordRow->setSpacing(6);

    passwordEdit_ = new QLineEdit(card);
    passwordEdit_->setEchoMode(QLineEdit::Password);
    passwordEdit_->setPlaceholderText(QString::fromUtf8("Введите пароль"));
    passwordRow->addWidget(passwordEdit_, 1);

    togglePasswordBtn_ = new QPushButton(QString::fromUtf8("Показать"), card);
    togglePasswordBtn_->setCheckable(true);
    passwordRow->addWidget(togglePasswordBtn_);

    formLayout->addRow(QString::fromUtf8("Пароль:"), passwordRow);

    statusLabel_ = new QLabel(card);
    statusLabel_->setWordWrap(true);
    statusLabel_->hide();
    cardLayout->addWidget(statusLabel_);

    auto* buttonsLayout = new QHBoxLayout();
    buttonsLayout->setSpacing(10);

    loginBtn_ = new QPushButton(QString::fromUtf8("Войти"), card);
    loginBtn_->setDefault(true);
    buttonsLayout->addWidget(loginBtn_, 1);

    registerBtn_ = new QPushButton(QString::fromUtf8("Регистрация"), card);
    buttonsLayout->addWidget(registerBtn_, 1);

    cardLayout->addLayout(buttonsLayout);
    outerLayout->addStretch(1);

    connect(loginBtn_, &QPushButton::clicked, this, &LoginWindow::onLoginClicked);
    connect(registerBtn_, &QPushButton::clicked, this, &LoginWindow::onRegisterClicked);
    connect(togglePasswordBtn_, &QPushButton::toggled, this, &LoginWindow::onTogglePasswordVisibility);
    connect(loginEdit_, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
    connect(passwordEdit_, &QLineEdit::returnPressed, this, &LoginWindow::onLoginClicked);
}

void LoginWindow::prepareForShow() {
    passwordEdit_->clear();
    statusLabel_->clear();
    statusLabel_->hide();

    if (context_.auth().needsBootstrap()) {
        openRegistration(true);
    }
    if (loginEdit_->text().trimmed().isEmpty()) {
        loginEdit_->setFocus();
    }
    else {
        passwordEdit_->setFocus();
    }
}

void LoginWindow::onTogglePasswordVisibility(bool checked) {
    passwordEdit_->setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
    togglePasswordBtn_->setText(checked ? QString::fromUtf8("Скрыть") : QString::fromUtf8("Показать"));
}

void LoginWindow::showError(const QString& text) {
    statusLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
    statusLabel_->setText(text);
    statusLabel_->show();
}

void LoginWindow::showInfo(const QString& text) {
    statusLabel_->setObjectName(QStringLiteral("SuccessLabel"));
    statusLabel_->style()->unpolish(statusLabel_);
    statusLabel_->style()->polish(statusLabel_);
    statusLabel_->setText(text);
    statusLabel_->show();
}

void LoginWindow::onLoginClicked() {
    const QString loginText = loginEdit_->text().trimmed();
    const QString passText = passwordEdit_->text();

    if (loginText.isEmpty() || passText.isEmpty()) {
        showError(QString::fromUtf8("Заполните поля «Логин или email» и «Пароль»."));
        return;
    }

    try {
        context_.auth().login(loginText.toStdString(), passText.toStdString(), context_.now());
        statusLabel_->hide();
        passwordEdit_->clear();
        emit loginSucceeded();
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

void LoginWindow::onRegisterClicked() {
    openRegistration(context_.auth().needsBootstrap());
}

void LoginWindow::openRegistration(bool bootstrapMode) {
    RegisterDialog dialog(context_, bootstrapMode, this);
    if (dialog.exec() == QDialog::Accepted) {
        loginEdit_->setText(dialog.createdLogin());
        passwordEdit_->clear();
        passwordEdit_->setFocus();
        showInfo(bootstrapMode
            ? QString::fromUtf8("Администратор создан. Введите пароль для входа.")
            : QString::fromUtf8("Регистрация выполнена. Введите пароль для входа."));
    }
}