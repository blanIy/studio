#pragma once
#include <functional>
#include <vector>

#include <QDate>
#include <QWidget>

class QGridLayout;
class QLabel;
class QPushButton;
class ThemeManager;

// Календарь месяца: дни скруглёнными плитками, сегодня залит акцентом, прошлые приглушены,
// дни без свободных окон серые. Данные о свободных окнах задаёт владелец через функцию.
class MonthGrid : public QWidget {
    Q_OBJECT
public:
    using Availability = std::function<bool(const QDate&)>;

    explicit MonthGrid(const QDate& today, QWidget* parent = nullptr);

    void setAvailability(Availability fn);
    void setMonth(const QDate& anyDayOfMonth);
    void setSelected(const QDate& day);
    QDate month() const { return month_; }
    void rebuild();

signals:
    void dayClicked(const QDate& day);

private:
    void shiftMonth(int delta);

    QDate today_;
    QDate month_;
    QDate selected_;
    Availability availability_;
    QLabel* titleLabel_ = nullptr;
    QPushButton* prevBtn_ = nullptr;
    QPushButton* nextBtn_ = nullptr;
    QGridLayout* grid_ = nullptr;
    std::vector<QPushButton*> tiles_;
};
