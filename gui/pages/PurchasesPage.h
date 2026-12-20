#pragma once
#include <QHash>

#include "PageBase.h"

class QCheckBox;
class QLabel;
class QPushButton;
class QTableWidget;
class AppContext;
class ThemeManager;

// «Мои покупки»: неоплаченные позиции (корзина) и оплата выбранных картой.
class PurchasesPage : public PageBase {
    Q_OBJECT
public:
    PurchasesPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    std::vector<int> selectedIds() const;
    void updateTotals();
    void onPay(bool all);
    void onRemove(int itemId);

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
    QLabel* discountLabel_ = nullptr;
    QLabel* totalLabel_ = nullptr;
    QPushButton* payBtn_ = nullptr;
    QPushButton* payAllBtn_ = nullptr;
    QLabel* emptyLabel_ = nullptr;
    bool rebuilding_ = false;
};
