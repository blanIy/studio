#pragma once
#include "PageBase.h"

class QDateEdit;
class QLabel;
class QTableWidget;
class AppContext;

// «Мои начисления» (звукорежиссёр): оплата за часы и процент за треки за выбранный период.
class PayrollPage : public PageBase {
    Q_OBJECT
public:
    explicit PayrollPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    AppContext& context_;
    QDateEdit* from_ = nullptr;
    QDateEdit* to_ = nullptr;
    QLabel* summary_ = nullptr;
    QTableWidget* table_ = nullptr;
};
