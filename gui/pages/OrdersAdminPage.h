#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// «Заказы» (администратор): очередь позиций без слота (назначение исполнителя, завершение) и все оплаченные позиции.
class OrdersAdminPage : public PageBase {
    Q_OBJECT
public:
    OrdersAdminPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    int selectedQueueItem() const;
    void assign();
    void finish();

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* queue_ = nullptr;
    QTableWidget* all_ = nullptr;
};
