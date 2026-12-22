#pragma once
#include <QString>
#include <QWidget>

#include "PageBase.h"
#include <vector>

class QEvent;
class QFrame;
class QGridLayout;
class QLabel;
class QObject;
class QResizeEvent;
class QTableWidget;
class AppContext;
class EmptyState;
class ImagePanel;
class MetricCard;
class Session;
class DateTime;
class ThemeManager;

class DashboardPage : public PageBase {
    Q_OBJECT
public:
    explicit DashboardPage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh() override;
    bool eventFilter(QObject* watched, QEvent* event) override;


protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void refreshTableTheme() const;

private:
    void addMetricCard(const QString& icon, const QString& caption, const QString& value, const QString& token, const QString& navigateKey);
    std::vector<const Session*> adminCards(const DateTime& now, std::size_t unread);
    std::vector<const Session*> clientCards(int personId, const DateTime& now, std::size_t unread);
    std::vector<const Session*> engineerCards(int personId, const DateTime& now, std::size_t unread);
    void clearCards();
    void relayoutCards();
    void populateSessionsTable(const std::vector<const Session*>& shownSessions);
    QColor statusColorFor(const QString& statusKey) const;

    AppContext& context_;
    ThemeManager& themeManager_;
    ImagePanel* heroBanner_ = nullptr;
    QLabel* greetingLabel_ = nullptr;
    QLabel* roleMetaLabel_ = nullptr;
    QGridLayout* cardsLayout_ = nullptr;
    std::vector<MetricCard*> metricCards_;
    QLabel* tableTitleLabel_ = nullptr;
    QTableWidget* sessionsTable_ = nullptr;
    EmptyState* emptyState_ = nullptr;
};