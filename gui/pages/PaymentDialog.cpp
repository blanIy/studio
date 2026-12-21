#include "PaymentDialog.h"

#include <memory>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "Format.h"
#include "PasswordField.h"
#include "UiKit.h"

PaymentDialog::PaymentDialog(const QString& amountText, ThemeManager& themeManager, QWidget* parent) : QDialog(parent) {
    setWindowTitle(Format::ru("Оплата картой"));
    setMinimumWidth(420);
    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);
    root->addWidget(ui::label(Format::ru("К оплате: %1").arg(amountText), "price", this));
    root->addWidget(ui::label(Format::ru("Это учебная оплата: деньги не списываются, данные карты нигде не сохраняются. "
                                         "Подойдёт любая карта, например 4242 4242 4242 4242."),
                              "caption", this));
    auto formOwner = std::make_unique<QFormLayout>();
    auto* form = formOwner.get();
    number_ = new QLineEdit(this);
    number_->setPlaceholderText(QStringLiteral("0000 0000 0000 0000"));
    number_->setMaxLength(23);
    holder_ = new QLineEdit(this);
    holder_->setPlaceholderText(QStringLiteral("IVAN PETROV"));
    expiry_ = new QLineEdit(this);
    expiry_->setPlaceholderText(Format::ru("ММ/ГГ"));
    expiry_->setMaxLength(5);
    cvv_ = new PasswordField(themeManager, this);
    cvv_->setMaxLength(4);
    form->addRow(Format::ru("Номер карты"), number_);
    form->addRow(Format::ru("Владелец"), holder_);
    form->addRow(Format::ru("Срок действия"), expiry_);
    form->addRow(QStringLiteral("CVV"), cvv_);
    root->addLayout(formOwner.release());
    error_ = ui::label(QString(), nullptr, this);
    error_->setProperty("state", QStringLiteral("danger"));
    root->addWidget(error_);

    auto* buttons = new QDialogButtonBox(this);
    QPushButton* pay = buttons->addButton(Format::ru("Оплатить"), QDialogButtonBox::AcceptRole);
    pay->setProperty("variant", QStringLiteral("primary"));
    QPushButton* cancel = buttons->addButton(Format::ru("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", QStringLiteral("secondary"));
    root->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &PaymentDialog::validateAndAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

PaymentDialog::~PaymentDialog() {
    clearFields();
}

void PaymentDialog::validateAndAccept() {
    if (number_->text().trimmed().isEmpty() || holder_->text().trimmed().isEmpty() || expiry_->text().trimmed().isEmpty() ||
        cvv_->text().isEmpty()) {
        error_->setText(Format::ru("Заполните все поля карты"));
        return;
    }
    accept();
}

PaymentDetails PaymentDialog::details() const {
    PaymentDetails d;
    d.cardNumber = Format::std8(number_->text().trimmed());
    d.holder = Format::std8(holder_->text().trimmed());
    d.expiry = Format::std8(expiry_->text().trimmed());
    d.cvv = Format::std8(cvv_->text());
    return d;
}

void PaymentDialog::clearFields() {
    number_->clear();
    holder_->clear();
    expiry_->clear();
    cvv_->clear();
}
