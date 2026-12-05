#pragma once
#include <QWidget>

class QGridLayout;
class QLabel;
class QTableWidget;
class AppContext;

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(AppContext& context, QWidget* parent = nullptr);

    void refresh();

private:
    void addMetricCard(int row, int col, const QString& caption, const QString& value);
    void clearCards();

    AppContext& context_;
    QLabel* greetingLabel_ = nullptr;
    QLabel* roleHintLabel_ = nullptr;
    QGridLayout* cardsLayout_ = nullptr;
    QLabel* tableTitleLabel_ = nullptr;
    QTableWidget* sessionsTable_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
};