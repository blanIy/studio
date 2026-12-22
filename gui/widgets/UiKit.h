#pragma once
#include <functional>
#include <string>

#include <QScrollArea>
#include <QString>
#include <QStringList>
#include <QVariant>

class QFrame;
class QLabel;
class QLayout;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;
class QWidget;
class ThemeManager;

// Небольшой набор помощников, чтобы страницы не дублировали одну и ту же вёрстку.
namespace ui {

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

void error(QWidget* parent, const QString& message);
void info(QWidget* parent, const QString& title, const QString& message);
bool confirm(QWidget* parent, const QString& title, const QString& message);

// Выполняет действие; исключения предметной области показываются окном. Возвращает true при успехе.
bool guarded(QWidget* parent, const std::function<void()>& action);

}  // namespace ui
