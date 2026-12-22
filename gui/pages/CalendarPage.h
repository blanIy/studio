#pragma once
#include <QColor>
#include <QDate>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QWidget>

#include "PageBase.h"
#include <vector>

class QComboBox;
class QLabel;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QPushButton;
class QScrollArea;
class AppContext;
class Session;
class ThemeManager;

struct CalendarBlock {
    const Session* session = nullptr;
    QRectF rect;
};

struct FreeSlotRect {
    QDate day;
    int startMinutes = 0;
    QRectF rect;
};

class WeekScheduleGrid : public QWidget {
    Q_OBJECT
public:
    explicit WeekScheduleGrid(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void setWeekStart(const QDate& monday);
    void setRoomFilter(int roomId);
    void setFreeSlotsEnabled(bool enabled, int roomId, int engineerId, double hours);
    void refreshData();

    QSize sizeHint() const override;

signals:
    void sessionClicked(const Session* session);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    void drawFreeSlots(QPainter& painter, qreal gridLeft, qreal gridTop, qreal colWidth, const QColor& color);
    void drawSessionBlocks(QPainter& painter, qreal gridLeft, qreal gridTop, qreal colWidth, const QColor& color);
    QColor sessionFillColor(const Session& s) const;
    void recomputeFreeSlots();

    AppContext& context_;
    ThemeManager& themeManager_;
    QDate weekStart_;
    int roomFilter_ = 0;
    bool highlightFree_ = false;
    int freeRoomId_ = 0;
    int freeEngineerId_ = 0;
    double freeHours_ = 1.0;

    std::vector<const Session*> visibleSessions_;
    std::vector<CalendarBlock> blocks_;
    std::vector<FreeSlotRect> freeSlots_;
};

class CalendarPage : public PageBase {
    Q_OBJECT
public:
    explicit CalendarPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void refresh() override;

private slots:
    void onPrevWeek();
    void onNextWeek();
    void onTodayClicked();
    void onRoomChanged(int index);
    void onFreeSlotsToggled(bool checked);
    void onFreeSlotParamsChanged();
    void onSessionClicked(const Session* session);

private:
    static QDate mondayOf(const QDate& date);
    void updateWeekLabel();
    void populateFilterCombos();
    void editSession(const Session* session);

    AppContext& context_;
    ThemeManager& themeManager_;

    QPushButton* prevWeekBtn_ = nullptr;
    QPushButton* todayBtn_ = nullptr;
    QPushButton* nextWeekBtn_ = nullptr;
    QLabel* weekRangeLabel_ = nullptr;
    QComboBox* roomFilterCombo_ = nullptr;

    QWidget* freeSlotBar_ = nullptr;
    QPushButton* freeSlotsBtn_ = nullptr;
    QComboBox* freeRoomCombo_ = nullptr;
    QComboBox* freeEngineerCombo_ = nullptr;
    QComboBox* freeHoursCombo_ = nullptr;
    QLabel* freeHintLabel_ = nullptr;

    QScrollArea* gridScrollArea_ = nullptr;
    WeekScheduleGrid* scheduleGrid_ = nullptr;

    QDate currentMonday_;
};