#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// «Пользователи» (администратор): учётные записи, создание персонала, смена пароля, удаление.
class UsersPage : public PageBase {
    Q_OBJECT
public:
    UsersPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    int selectedId() const;
    void createAccount();
    void resetPassword();
    void removeAccount();
    void loadDemoData();

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
};
