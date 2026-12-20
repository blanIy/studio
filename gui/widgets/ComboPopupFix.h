#pragma once
#include <QComboBox>
#include <QEvent>
#include <QListView>
#include <QObject>

// Исправляет выпадающие списки с QSS: у стандартного представления высота окна считается без учёта
// отступов элементов, из-за чего последний пункт обрезается. Фильтр ставится один раз на QApplication
// и подменяет представление каждого QComboBox обычным QListView при первой отрисовке.
class ComboPopupFix : public QObject {
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::Polish) {
            auto* combo = qobject_cast<QComboBox*>(watched);
            if (combo != nullptr && !combo->property("studioPopupFixed").toBool()) {
                combo->setProperty("studioPopupFixed", true);
                auto* view = new QListView(combo);
                view->setTextElideMode(Qt::ElideNone);
                combo->setView(view);
                combo->setMaxVisibleItems(12);
            }
        }
        return QObject::eventFilter(watched, event);
    }
};
