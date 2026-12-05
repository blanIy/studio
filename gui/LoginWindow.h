#pragma once
#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class AppContext;

class LoginWindow : public QWidget {
    Q_OBJECT
public:
    explicit LoginWindow(AppContext& context, QWidget* parent = nullptr);

    void prepareForShow();

signals:
    void loginSucceeded();

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onTogglePasswordVisibility(bool checked);

private:
    void showError(const QString& text);
    void showInfo(const QString& text);
    void openRegistration(bool bootstrapMode);

    AppContext& context_;
    QLineEdit* loginEdit_ = nullptr;
    QLineEdit* passwordEdit_ = nullptr;
    QPushButton* togglePasswordBtn_ = nullptr;
    QPushButton* loginBtn_ = nullptr;
    QPushButton* registerBtn_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};