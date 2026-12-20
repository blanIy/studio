#include "OrdersHistoryPage.h"

#include <QHeaderView>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {
enum Column { ColNo, ColDate, ColService, ColDetails, ColPrice, ColStatus, ColMore };
}

OrdersHistoryPage::OrdersHistoryPage(AppContext& context, QWidget* parent) : PageBase(parent), context_(context) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Купленные услуги"), Format::ru("История оплаченных заказов и статусы выполнения"), nullptr, this));
    table_ = ui::table({ Format::ru("№"), Format::ru("Оформлено"), Format::ru("Услуга"), Format::ru("Параметры"), Format::ru("Цена"),
                         Format::ru("Статус"), QString() }, this);
    table_->horizontalHeader()->setSectionResizeMode(ColDetails, QHeaderView::Stretch);
    root->addWidget(table_, 1);
}

void OrdersHistoryPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::CLIENT) return;
    std::vector<const OrderItem*> paid;
    for (const OrderItem* item : context_.checkout().myItems())
        if (!item->isUnpaid()) paid.push_back(item);
    table_->setRowCount(static_cast<int>(paid.size()));
    int row = 0;
    for (const OrderItem* item : paid) {
        const OrderItemData& d = item->data();
        ui::setCell(table_, row, ColNo, QString::number(d.orderId));
        ui::setCell(table_, row, ColDate, Format::dateTime(d.createdAt));
        ui::setCell(table_, row, ColService, Format::itemTitle(*item));
        ui::setCell(table_, row, ColDetails, Format::itemDetails(context_.studio(), *item));
        QString price = Format::money(d.price);
        if (d.refundedAmount > 0.0) price += Format::ru(" (возврат %1)").arg(Format::money(d.refundedAmount));
        ui::setCell(table_, row, ColPrice, price);
        ui::setCell(table_, row, ColStatus, Format::qs(context_.orders().statusText(*item, context_.now())));
        auto* more = ui::button(Format::ru("Подробнее"), "ghost", table_);
        const int id = item->getId();
        connect(more, &QPushButton::clicked, this, [this, id]() { showDetails(id); });
        table_->setCellWidget(row, ColMore, more);
        ++row;
    }
    table_->resizeRowsToContents();
}

void OrdersHistoryPage::showDetails(int itemId) {
    const OrderItem& item = context_.studio().orderItems().get(itemId);
    const OrderItemData& d = item.data();
    QStringList lines;
    lines << Format::ru("Услуга: %1").arg(Format::itemTitle(item));
    lines << Format::ru("Цена: %1").arg(Format::money(d.price));
    if (d.engineerId != 0) lines << Format::ru("Исполнитель: %1").arg(Format::engineerName(context_.studio(), d.engineerId));
    if (d.hasSlot) lines << Format::ru("Время: %1, %2").arg(Format::dateTime(d.slotStart), Format::roomName(context_.studio(), d.params.roomId));
    if (d.projectId != 0) lines << Format::ru("Проект: %1").arg(Format::projectTitle(context_.studio(), d.projectId));
    for (const auto& [key, value] : d.details) lines << QStringLiteral("%1: %2").arg(Format::qs(key), Format::qs(value));
    for (const OrderFile& f : d.files) lines << Format::ru("Файл (%1): %2").arg(Format::qs(f.role), Format::qs(f.path));
    ui::info(this, Format::ru("Позиция заказа №%1").arg(d.orderId), lines.join(QLatin1Char('\n')));
}
