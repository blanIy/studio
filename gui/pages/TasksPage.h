#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// «Мои задания» (звукорежиссёр): позиции заказов без слота, назначенные ему: начать и завершить работу.
class TasksPage : public PageBase {
    Q_OBJECT
public:
    TasksPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    int selectedId() const;

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
};
