#pragma once
#include <QString>
#include <QWidget>

// Общий предок страниц: обновление данных и сигналы наружу (сохранение и переходы выполняет окно).
class PageBase : public QWidget {
    Q_OBJECT
public:
    explicit PageBase(QWidget* parent = nullptr) : QWidget(parent) {}
    virtual void refresh() { /* Pages without dynamic content have nothing to reload. */ }

signals:
    void dataChanged();                          // состояние ядра изменилось: сохранить и обновить остальные страницы
    void navigateRequested(const QString& key);  // перейти на другую страницу меню
};
