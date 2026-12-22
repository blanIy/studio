#pragma once
#include <QColor>
#include <QString>
#include <vector>

#include "BookingRequest.h"
#include <QWidget>

class QLabel;
class QPushButton;
class QTabWidget;
class QTableWidget;
class AppContext;
class EmptyState;
class ThemeManager;

class RequestsPage : public QWidget {
    Q_OBJECT
public:
    explicit RequestsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void refresh();

signals:
    void dataChanged();

private slots:
    void onNewRequestClicked();
    void onCancelClicked();
    void onApproveClicked();
    void onRejectClicked();
    void refreshThemeColors() const;

private:
    void populateClientTable(const std::vector<const BookingRequest*>& items);
    void populateAdminTable(QTableWidget* table, const std::vector<const BookingRequest*>& items, bool pendingMode);
    QColor statusColorFor(RequestStatus st) const;
    int selectedRequestId(const QTableWidget* table) const;

    AppContext& context_;
    ThemeManager& themeManager_;

    QPushButton* newRequestBtn_ = nullptr;

    QWidget* clientView_ = nullptr;
    QTableWidget* clientTable_ = nullptr;
    EmptyState* clientEmpty_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;

    QWidget* adminView_ = nullptr;
    QTabWidget* adminTabs_ = nullptr;
    QTableWidget* pendingTable_ = nullptr;
    EmptyState* pendingEmpty_ = nullptr;
    QTableWidget* allTable_ = nullptr;
    EmptyState* allEmpty_ = nullptr;
    QPushButton* approveBtn_ = nullptr;
    QPushButton* rejectBtn_ = nullptr;
};