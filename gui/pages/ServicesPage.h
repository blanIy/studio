#pragma once
#include <QWidget>

class QFrame;
class QLabel;
class QTableWidget;
class QWidget;
class AppContext;
class EmptyState;
class ThemeManager;

class ServicesPage : public QWidget {
    Q_OBJECT
public:
    explicit ServicesPage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh();

private:
    AppContext& context_;
    ThemeManager& themeManager_;
    QWidget* contentContainer_ = nullptr;
    QLabel* roomsTitle_ = nullptr;
    QTableWidget* roomsTable_ = nullptr;
    QLabel* engineersTitle_ = nullptr;
    QTableWidget* engineersTable_ = nullptr;
    QFrame* noteCard_ = nullptr;
    EmptyState* emptyState_ = nullptr;
};