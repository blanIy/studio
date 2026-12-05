#pragma once
#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;
class AppContext;

class RegisterDialog : public QDialog {
    Q_OBJECT
public:
    RegisterDialog(AppContext& context, bool bootstrapMode, QWidget* parent = nullptr);

    QString createdLogin() const { return createdLogin_; }

private slots:
    void onSubmitClicked();
    void updatePasswordHints();

private:
    AppContext& context_;
    bool bootstrapMode_ = false;
    QString createdLogin_;

    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* emailEdit_ = nullptr;
    QLineEdit* phoneEdit_ = nullptr;
    QLineEdit* bandEdit_ = nullptr;
    QLineEdit* loginEdit_ = nullptr;
    QLineEdit* passwordEdit_ = nullptr;
    QLineEdit* confirmEdit_ = nullptr;
    QLabel* rulesLabel_ = nullptr;
    QLabel* errorLabel_ = nullptr;
    QPushButton* submitBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
};