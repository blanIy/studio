#pragma once
#include <QDialog>

#include "PaymentGateway.h"

class PasswordField;
class QLabel;
class QLineEdit;
class ThemeManager;

// Ввод данных карты. Данные живут только в полях диалога и очищаются после оплаты; в файл не пишутся.
class PaymentDialog : public QDialog {
    Q_OBJECT
public:
    PaymentDialog(const QString& amountText, ThemeManager& themeManager, QWidget* parent = nullptr);
    ~PaymentDialog() override;

    PaymentDetails details() const;
    void clearFields();

private:
    void validateAndAccept();

    QLineEdit* number_ = nullptr;
    QLineEdit* holder_ = nullptr;
    QLineEdit* expiry_ = nullptr;
    PasswordField* cvv_ = nullptr;
    QLabel* error_ = nullptr;
};
