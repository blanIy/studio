#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;

// «Купленные услуги»: оплаченные позиции клиента со статусами, возвратами и подробностями.
class OrdersHistoryPage : public PageBase {
    Q_OBJECT
public:
    explicit OrdersHistoryPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    void showDetails(int itemId);

    AppContext& context_;
    QTableWidget* table_ = nullptr;
};
