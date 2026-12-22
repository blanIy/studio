#pragma once
#include <QHash>
#include <QMainWindow>
#include <QString>

#include "User.h"

class QCloseEvent;
class QLabel;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVariantAnimation;
class QWidget;
class AppContext;
class CatalogPage;
class NotificationBell;
class PageBase;
class ThemeManager;
class ThemeToggleButton;
class UserChip;

// Главное окно: шапка с гамбургером, колокольчиком и профилем; выезжающее дерево меню по роли; стопка страниц.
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
    void onHeaderLoginClicked();
    void onProfileAction();
    void onLogoutAction();
    void onAboutAction();
    void applyThemeIcons();
    void onDataChanged();
    void onGuestOrderRequested(int serviceId);

private:
    struct NavSpec {
        QString key;
        QString title;
        QString icon;
    };

    void setupTopHeader();
    void clearPages();
    void addPage(const QString& key, QWidget* page);
    QTreeWidgetItem* addNavItem(const NavSpec& spec, QTreeWidgetItem* parent = nullptr);
    void addCatalogGroup();
    void buildGuestMenu();
    void buildClientMenu();
    void buildEngineerMenu();
    void buildAdminMenu();
    void finishMenu(const QString& firstKey);
    void navigate(const QString& key);
    void setSidebarOpen(bool open, bool animate = true);
    void updateSidebarWidth();
    void updateBell();
    void refreshPages();

    AppContext& context_;
    ThemeManager& themeManager_;
    QWidget* sidebar_ = nullptr;
    QTreeWidget* navTree_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    QVariantAnimation* sidebarAnim_ = nullptr;
    CatalogPage* catalogPage_ = nullptr;
    QHash<QString, QWidget*> pages_;
    QHash<QString, QTreeWidgetItem*> items_;
    int sidebarWidth_ = 260;
    bool sidebarOpen_ = false;
    bool guestMode_ = true;
    bool refreshing_ = false;
    int pendingServiceId_ = 0;
    struct HeaderControls {
        QToolButton* hamburger_ = nullptr;
        QLabel* headerLogoLabel_ = nullptr;
        QLabel* headerSectionLabel_ = nullptr;
        NotificationBell* bell_ = nullptr;
        ThemeToggleButton* themeToggle_ = nullptr;
        QPushButton* headerLoginBtn_ = nullptr;
        UserChip* userChip_ = nullptr;
    };
    HeaderControls header_;


};
