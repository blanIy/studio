#include "RegisterDialog.h"

#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Exceptions.h"
#include "PasswordPolicy.h"
#include "Person.h"

RegisterDialog::RegisterDialog(AppContext& context, bool bootstrapMode, QWidget* parent)
    : QDialog(parent), context_(context), bootstrapMode_(bootstrapMode) {
    setWindowTitle(bootstrapMode_
        ? QString::fromUtf8("Создание первого администратора")
        : QString::fromUtf8("Регистрация клиента"));
    setMinimumSize(480, 460);
    setModal(true);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(20, 20, 20, 20);
    mainLayout->setSpacing(12);

    auto* headerLabel = new QLabel(
        bootstrapMode_
        ? QString::fromUtf8("Первый запуск: создание администратора")
        : QString::fromUtf8("Регистрация нового клиента"),
        container);
    headerLabel->setObjectName(QStringLiteral("TitleLabel"));
    mainLayout->addWidget(headerLabel);

    auto* formLayout = new QFormLayout();
    formLayout->setSpacing(10);
    mainLayout->addLayout(formLayout);

    if (!bootstrapMode_) {
        nameEdit_ = new QLineEdit(container);
        nameEdit_->setPlaceholderText(QString::fromUtf8("Иван Иванов"));
        formLayout->addRow(QString::fromUtf8("ФИО:"), nameEdit_);

        emailEdit_ = new QLineEdit(container);
        emailEdit_->setPlaceholderText(QString::fromUtf8("user@example.com"));
        formLayout->addRow(QString::fromUtf8("Email:"), emailEdit_);

        phoneEdit_ = new QLineEdit(container);
        phoneEdit_->setPlaceholderText(QString::fromUtf8("+375291234567"));
        formLayout->addRow(QString::fromUtf8("Телефон:"), phoneEdit_);

        bandEdit_ = new QLineEdit(container);
        bandEdit_->setPlaceholderText(QString::fromUtf8("Название группы или псевдоним"));
        formLayout->addRow(QString::fromUtf8("Группа / артист:"), bandEdit_);
    }

    loginEdit_ = new QLineEdit(container);
    loginEdit_->setPlaceholderText(QString::fromUtf8("4–20 символов: латиница, цифры, _"));
    formLayout->addRow(QString::fromUtf8("Логин:"), loginEdit_);

    passwordEdit_ = new QLineEdit(container);
    passwordEdit_->setEchoMode(QLineEdit::Password);
    formLayout->addRow(QString::fromUtf8("Пароль:"), passwordEdit_);

    confirmEdit_ = new QLineEdit(container);
    confirmEdit_->setEchoMode(QLineEdit::Password);
    formLayout->addRow(QString::fromUtf8("Подтверждение:"), confirmEdit_);

    rulesLabel_ = new QLabel(container);
    rulesLabel_->setWordWrap(true);
    rulesLabel_->setObjectName(QStringLiteral("SubtitleLabel"));
    mainLayout->addWidget(rulesLabel_);

    errorLabel_ = new QLabel(container);
    errorLabel_->setWordWrap(true);
    errorLabel_->setObjectName(QStringLiteral("ErrorLabel"));
    errorLabel_->hide();
    mainLayout->addWidget(errorLabel_);

    mainLayout->addStretch(1);

    auto* btnLayout = new QHBoxLayout();
    btnLayout->addStretch(1);

    cancelBtn_ = new QPushButton(QString::fromUtf8("Отмена"), container);
    btnLayout->addWidget(cancelBtn_);

    submitBtn_ = new QPushButton(
        bootstrapMode_ ? QString::fromUtf8("Создать администратора")
        : QString::fromUtf8("Зарегистрироваться"),
        container);
    submitBtn_->setDefault(true);
    btnLayout->addWidget(submitBtn_);

    mainLayout->addLayout(btnLayout);

    connect(submitBtn_, &QPushButton::clicked, this, &RegisterDialog::onSubmitClicked);
    connect(cancelBtn_, &QPushButton::clicked, this, &QDialog::reject);
    connect(loginEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);
    connect(passwordEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);
    connect(confirmEdit_, &QLineEdit::textChanged, this, &RegisterDialog::updatePasswordHints);

    updatePasswordHints();
}

void RegisterDialog::updatePasswordHints() {
    const std::string login = loginEdit_->text().trimmed().toStdString();
    const std::string pass = passwordEdit_->text().toStdString();
    const std::string confirm = confirmEdit_->text().toStdString();

    const int score = PasswordPolicy::strengthScore(pass);
    const auto violations = PasswordPolicy::validatePassword(login, pass, confirm);

    QString text = QString::fromUtf8("Надёжность пароля: %1/4").arg(score);
    if (violations.empty()) {
        text += QString::fromUtf8("\n✓ Все требования к паролю выполнены.");
    }
    else {
        for (const auto& v : violations) {
            text += QString::fromUtf8("\n• ") + QString::fromUtf8(v.c_str());
        }
    }
    rulesLabel_->setText(text);
}

void RegisterDialog::onSubmitClicked() {
    errorLabel_->hide();

    const QString loginQ = loginEdit_->text().trimmed();
    const std::string login = loginQ.toStdString();
    const std::string pass = passwordEdit_->text().toStdString();
    const std::string confirm = confirmEdit_->text().toStdString();

    try {
        if (bootstrapMode_) {
            context_.auth().bootstrapAdmin(login, pass, confirm);
        }
        else {
            Client cl(0,
                nameEdit_->text().trimmed().toStdString(),
                phoneEdit_->text().trimmed().toStdString(),
                emailEdit_->text().trimmed().toStdString(),
                bandEdit_->text().trimmed().toStdString(),
                0.0);
            context_.auth().registerClientAccount(login, pass, confirm, std::move(cl));
        }
    }
    catch (const WeakPasswordException& e) {
        QString msg = QString::fromUtf8("Пароль не соответствует требованиям:");
        for (const auto& v : e.violations()) {
            msg += QString::fromUtf8("\n• ") + QString::fromUtf8(v.c_str());
        }
        errorLabel_->setText(msg);
        errorLabel_->show();
        return;
    }
    catch (const StudioException& e) {
        errorLabel_->setText(QString::fromUtf8(e.what()));
        errorLabel_->show();
        return;
    }
    catch (const std::exception& e) {
        QMessageBox::critical(this, QString::fromUtf8("Ошибка"), QString::fromUtf8(e.what()));
        return;
    }

    try {
        context_.save();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(
            this,
            QString::fromUtf8("Предупреждение"),
            QString::fromUtf8("Учётная запись создана, но данные не удалось записать на диск: %1. Они будут сохранены при выходе из программы")
            .arg(QString::fromUtf8(e.what())));
    }
    catch (const std::exception& e) {
        QMessageBox::warning(
            this,
            QString::fromUtf8("Предупреждение"),
            QString::fromUtf8("Учётная запись создана, но данные не удалось записать на диск: %1. Они будут сохранены при выходе из программы")
            .arg(QString::fromUtf8(e.what())));
    }

    createdLogin_ = loginQ;
    accept();
}