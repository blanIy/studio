#pragma once
#include <utility>
#include <exception>
#include <vector>
#include <memory>
#include <functional>
#include <string>

#include <QGridLayout>
#include <QLayout>
#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QVariant>

class QDateEdit;
class QFrame;
class QLabel;
class QLayout;
class QVBoxLayout;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;
class QWidget;
class ThemeManager;

// Небольшой набор помощников, чтобы страницы не дублировали одну и ту же вёрстку.
namespace ui {

struct ScrollPage {
    QWidget* container;
    QVBoxLayout* layout;
};
ScrollPage scrollPage(QWidget* parent);
ScrollPage scrollPageWithHeader(QWidget* parent, const QString& title, const QString& subtitle);
QScrollArea* dialogScroll(QWidget* parent);
QVBoxLayout* pageLayout(QWidget* parent, const QString& title, const QString& subtitle);
struct DateRangeEditors { QDateEdit* from; QDateEdit* to; };
DateRangeEditors dateRangeEditors(QWidget* parent);

QPushButton* button(const QString& text, const char* variant, QWidget* parent = nullptr);
QPushButton* iconButton(const QString& text, const QString& iconName, const char* variant, const ThemeManager& themeManager,
                        QWidget* parent = nullptr);
void setVariant(QWidget* w, const char* variant);
void setProp(QWidget* w, const char* name, const QVariant& value);  // динамическое свойство + перерисовка стиля

QFrame* card(QWidget* parent = nullptr);
QLabel* label(const QString& text, const char* role = nullptr, QWidget* parent = nullptr);

QTableWidget* table(const QStringList& headers, QWidget* parent = nullptr);
QTableWidgetItem* setCell(QTableWidget* t, int row, int col, const QString& text, const QVariant& data = QVariant());

QScrollArea* scroll(QWidget* content, QWidget* parent = nullptr);
void clearLayout(QLayout* layout);

void detachLayoutItems(QLayout* layout);
template <typename Widget>
void arrangeCards(QGridLayout* grid, const std::vector<Widget*>& cards, int columns) {
    detachLayoutItems(grid);
    for (std::size_t i = 0; i < cards.size(); ++i) {
        const auto index = static_cast<int>(i);
        grid->addWidget(cards[i], index / columns, index % columns);
    }
}
template <typename Widget>
void clearCards(QLayout* grid, std::vector<Widget*>& cards) {
    detachLayoutItems(grid);
    for (Widget* card : cards) {
        card->hide();
        card->deleteLater();
    }
    cards.clear();
}



void error(QWidget* parent, const QString& message);
void info(QWidget* parent, const QString& title, const QString& message);
bool confirm(QWidget* parent, const QString& title, const QString& message);

// Выполняет действие; исключения предметной области показываются окном. Возвращает true при успехе.
void reportException(QWidget* parent, const std::exception& error);
template <typename Action>
bool guarded(QWidget* parent, Action&& action) {
    try {
        std::forward<Action>(action)();
        return true;
    } catch (const std::exception& error) {
        reportException(parent, error);
    }
    return false;
}

}  // namespace ui
