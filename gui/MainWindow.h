#pragma once
#include <QMainWindow>

class QCloseEvent;
class QLabel;
class QListWidget;
class QStackedWidget;
class AppContext;
class DashboardPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(AppContext& context, QWidget* parent = nullptr);

    void rebuildForCurrentUser();

signals:
    void logoutRequested();

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    void onNavigationChanged(int row);
    void onProfileAction();
    void onLogoutAction();
    void onAboutAction();

private:
    void setupMenus();
    void clearPages();

    AppContext& context_;
    QListWidget* navList_ = nullptr;
    QStackedWidget* stack_ = nullptr;
    DashboardPage* dashboardPage_ = nullptr;
    QLabel* userStatusLabel_ = nullptr;
    bool loggingOut_ = false;
};