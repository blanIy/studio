#pragma once
#include <QMainWindow>
#include <QString>

#include "User.h"

class QCloseEvent;
class QLabel;
class QListWidget;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QWidget;
class AppContext;
class DashboardPage;
class ThemeManager;
class ThemeToggleButton;
class UserChip;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void showGuestMode();
    void rebuildForCurrentUser();

signals:
    void loginRequested(Role initialRole);

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onNavigationChanged(int row);
    void onHeaderLoginClicked();
    void onProfileAction();
    void onLogoutAction();
    void onAboutAction();
    void applyThemeIcons();

private:
    static QString iconNameForSection(const QString& title);
    void setupTopHeader();
    void clearPages();
    void updateSidebarWidth();
    void appendPublicSectionsForClient();

    AppContext& context_;
    ThemeManager& themeManager_;
    QLabel* headerLogoLabel_ = nullptr;
    QLabel* headerSectionLabel_ = nullptr;
    ThemeToggleButton* themeToggle_ = nullptr;
    QPushButton* headerLoginBtn_ = nullptr;
    UserChip* userChip_ = nullptr;
    QSplitter* splitter_ = nullptr;
    QWidget* sidebar_ = nullptr;
    QListWidget* navList_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    DashboardPage* dashboardPage_ = nullptr;
    bool guestMode_ = true;
};