#pragma once
#include <optional>

#include <QDate>
#include <QDialog>

#include "DateTime.h"
#include "Skills.h"

class QGridLayout;
class QLabel;
class QPushButton;
class AppContext;
class MonthGrid;
class ThemeManager;

// Что нужно знать, чтобы показать свободное время.
struct SlotQuery {
    int roomId = 0;
    bool roomFixed = false;         // зал задан тарифом и не меняется
    bool needsEngineer = true;      // у аренды звукорежиссёра нет
    int engineerId = 0;             // 0 = «любой» (умный подбор)
    std::optional<Skill> skill;
    double hours = 1.0;
    int clientId = 0;
};

struct SlotChoice {
    int roomId = 0;
    DateTime start;
};

// Календарь-попап: месяц плитками, под ним сетка времени (свободные кликабельны, занятые серые)
// и кнопка «Ближайшие свободные окна» (топ-5 по залам).
class SlotPickerDialog : public QDialog {
    Q_OBJECT
public:
    SlotPickerDialog(AppContext& context, const ThemeManager& themeManager, const SlotQuery& query, QWidget* parent = nullptr);

    std::optional<SlotChoice> choice() const { return choice_; }

private:
    std::vector<DateTime> slotsFor(int roomId, const QDate& day) const;
    void showDay(const QDate& day);
    void chooseSlot(int roomId, const DateTime& start);
    void showNearest();

    AppContext& context_;
    SlotQuery query_;
    QDate today_;
    QDate day_;
    MonthGrid* month_ = nullptr;
    QGridLayout* timeGrid_ = nullptr;
    QLabel* hintLabel_ = nullptr;
    QLabel* chosenLabel_ = nullptr;
    QWidget* nearestBox_ = nullptr;
    QPushButton* okBtn_ = nullptr;
    std::optional<SlotChoice> choice_;
    std::vector<QPushButton*> timeButtons_;
};
