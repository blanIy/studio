#pragma once
#include <QDialog>
#include <QString>

#include "User.h"

class QButtonGroup;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;
class AppContext;
class PasswordField;
class ThemeManager;

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void setInitialRole(Role role);

private slots:
    void onRoleChanged(int id);
    void onLoginClicked();
    void onRegisterClicked();
    void onBootstrapClicked();
    void applyThemeIcons();

private:
    Role selectedRole() const;
    void refreshRoleUi();
    void showError(const QString& text);
    void showInfo(const QString& text);

    AppContext& context_;
    ThemeManager& themeManager_;

    QButtonGroup* roleGroup_ = nullptr;
    QPushButton* adminTab_ = nullptr;
    QPushButton* engineerTab_ = nullptr;
    QPushButton* clientTab_ = nullptr;
    QLabel* roleHintLabel_ = nullptr;

    QWidget* credentialsContainer_ = nullptr;
    QLineEdit* loginEdit_ = nullptr;
    PasswordField* passwordEdit_ = nullptr;
    QPushButton* loginBtn_ = nullptr;
    QPushButton* registerBtn_ = nullptr;

    QFrame* bootstrapContainer_ = nullptr;
    QLabel* bootstrapInfoLabel_ = nullptr;
    QPushButton* bootstrapBtn_ = nullptr;

    QLabel* statusLabel_ = nullptr;
};