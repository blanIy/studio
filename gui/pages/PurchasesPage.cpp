#include "PurchasesPage.h"

#include <memory>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "PaymentDialog.h"
#include "UiKit.h"

namespace {
enum class Column { ColCheck, ColService, ColDetails, ColPrice, ColDelete };
}

PurchasesPage::PurchasesPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Мои покупки"),
                                   Format::ru("Неоплаченные услуги: отметьте нужные и оплатите картой. Время слотов бронируется при оплате"), nullptr, this));

    emptyLabel_ = ui::label(Format::ru("В корзине пусто. Выберите услугу в каталоге."), "caption", this);
    root->addWidget(emptyLabel_);

    table_ = ui::table({ QString(), Format::ru("Услуга"), Format::ru("Параметры"), Format::ru("Цена"), QString() }, this);
    table_->horizontalHeader()->setSectionResizeMode(static_cast<int>(Column::ColDetails), QHeaderView::Stretch);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    root->addWidget(table_, 1);

    auto bottomOwner = std::make_unique<QHBoxLayout>();
    auto* bottom = bottomOwner.get();
    discountLabel_ = ui::label(QString(), "caption", this);
    totalLabel_ = ui::label(QString(), "price", this);
    payBtn_ = ui::iconButton(Format::ru("Оплатить выбранные"), QStringLiteral("credit-card"), "primary", themeManager_, this);
    payAllBtn_ = ui::button(Format::ru("Оплатить все"), "secondary", this);
    bottom->addWidget(discountLabel_, 1);
    bottom->addWidget(totalLabel_);
    bottom->addWidget(payAllBtn_);
    bottom->addWidget(payBtn_);
    root->addLayout(bottomOwner.release());
    connect(payBtn_, &QPushButton::clicked, this, [this]() { onPay(false); });
    connect(payAllBtn_, &QPushButton::clicked, this, [this]() { onPay(true); });
}

void PurchasesPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::CLIENT) return;
    rebuilding_ = true;
    const auto items = context_.checkout().unpaidItems();
    table_->setRowCount(static_cast<int>(items.size()));
    int row = 0;
    for (const OrderItem* item : items) {
        auto* check = new QCheckBox(table_);
        check->setChecked(true);
        check->setProperty("itemId", item->getId());
        connect(check, &QCheckBox::toggled, this, [this]() { if (!rebuilding_) updateTotals(); });
        table_->setCellWidget(row, static_cast<int>(Column::ColCheck), check);
        ui::setCell(table_, row, static_cast<int>(Column::ColService), Format::itemTitle(*item), item->getId());
        ui::setCell(table_, row, static_cast<int>(Column::ColDetails), Format::itemDetails(context_.studio(), *item));
        ui::setCell(table_, row, static_cast<int>(Column::ColPrice), Format::money(context_.checkout().currentPrice(*item)));
        auto* remove = ui::iconButton(QString(), QStringLiteral("trash"), "ghost", themeManager_, table_);
        remove->setToolTip(Format::ru("Убрать из корзины"));
        const int id = item->getId();
        connect(remove, &QPushButton::clicked, this, [this, id]() { onRemove(id); });
        table_->setCellWidget(row, static_cast<int>(Column::ColDelete), remove);
        ++row;
    }
    table_->resizeRowsToContents();
    table_->setVisible(!items.empty());
    emptyLabel_->setVisible(items.empty());
    rebuilding_ = false;
    updateTotals();
}

std::vector<int> PurchasesPage::selectedIds() const {
    std::vector<int> ids;
    for (int r = 0; r < table_->rowCount(); ++r) {
        const auto* check = qobject_cast<QCheckBox*>(table_->cellWidget(r, static_cast<int>(Column::ColCheck)));
        if (check != nullptr && check->isChecked()) ids.push_back(check->property("itemId").toInt());
    }
    return ids;
}

void PurchasesPage::updateTotals() {
    const auto ids = selectedIds();
    double total = 0.0;
    ui::guarded(this, [this, &total, &ids]() { total = context_.checkout().unpaidTotal(ids); });
    const int clientId = context_.currentPersonId();
    const Client* c = context_.studio().queries().clients().find(clientId);
    const double discount = c != nullptr ? c->getDiscountPercent() : 0.0;
    discountLabel_->setText(discount > 0.0 ? Format::ru("Ваша скидка: %1 (уже учтена в ценах)").arg(Format::percent(discount)) : QString());
    totalLabel_->setText(Format::ru("Итого: %1").arg(Format::money(total)));
    payBtn_->setEnabled(!ids.empty());
    payAllBtn_->setEnabled(table_->rowCount() > 0);
}

void PurchasesPage::onRemove(int itemId) {
    if (!ui::confirm(this, Format::ru("Убрать позицию"), Format::ru("Убрать позицию из «Моих покупок»?"))) return;
    if (ui::guarded(this, [this, &itemId]() { context_.checkout().removeItem(itemId); })) emit dataChanged();
}

void PurchasesPage::onPay(bool all) {
    std::vector<int> ids;
    if (!all) ids = selectedIds();
    double total = 0.0;
    if (!ui::guarded(this, [this, &total, &ids]() { total = context_.checkout().unpaidTotal(ids); })) return;
    PaymentDialog dlg(Format::money(total), themeManager_, this);
    if (dlg.exec() != QDialog::Accepted) return;

    PaymentDetails card = dlg.details();
    CheckoutResult result;
    const bool ok = ui::guarded(this, [this, &result, &ids, &card]() { result = context_.checkout().checkout(ids, context_.gateway(), card, context_.now()); });
    card.clear();
    dlg.clearFields();
    if (!ok) {
        emit dataChanged();  // часть состояния могла измениться (например, цены)
        return;
    }
    emit dataChanged();
    ui::info(this, Format::ru("Оплата прошла"),
             Format::ru("Заказ №%1 оплачен на сумму %2.\nЗапись и статусы смотрите в «Мои записи» и «Купленные услуги».")
                 .arg(result.orderId).arg(Format::money(result.total)));
}
