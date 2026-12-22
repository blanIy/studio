#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;

// «Мои записи»: сеансы клиента с залом, адресом, звукорежиссёром и причиной переноса.
class MyBookingsPage : public PageBase {
    Q_OBJECT
public:
    explicit MyBookingsPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    AppContext& context_;
    QTableWidget* table_ = nullptr;
};
