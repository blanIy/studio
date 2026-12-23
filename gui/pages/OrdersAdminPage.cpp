#include "OrdersAdminPage.h"

#include <memory>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

OrdersAdminPage::OrdersAdminPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Заказы"), Format::ru("Очередь заказов без времени и история оплаченных позиций"), nullptr, this));
    auto* tabs = new QTabWidget(this);

    auto* queuePage = new QWidget(this);
    auto* ql = new QVBoxLayout(queuePage);
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    auto* assign = ui::iconButton(Format::ru("Назначить исполнителя"), QStringLiteral("users"), "primary", themeManager_, queuePage);
    auto* done = ui::iconButton(Format::ru("Завершить"), QStringLiteral("check"), "secondary", themeManager_, queuePage);
    bar->addWidget(assign);
    bar->addWidget(done);
    auto* brief = ui::iconButton(Format::ru("Параметры и срок"), QStringLiteral("edit"), "secondary", themeManager_, queuePage);
    bar->addWidget(brief);
    bar->addStretch(1);
    ql->addLayout(barOwner.release());
    queue_ = ui::table({ Format::ru("№ заказа"), Format::ru("Клиент"), Format::ru("Услуга"), Format::ru("Параметры"), Format::ru("Исполнитель"), Format::ru("Статус") }, queuePage);
    ql->addWidget(queue_, 1);
    tabs->addTab(queuePage, Format::ru("Очередь"));

    all_ = ui::table({ Format::ru("№ заказа"), Format::ru("Оплачено"), Format::ru("Клиент"), Format::ru("Услуга"), Format::ru("Цена"), Format::ru("Статус") }, this);
    tabs->addTab(all_, Format::ru("Все заказы"));
    root->addWidget(tabs, 1);

    connect(brief, &QPushButton::clicked, this, [this]() {
        const int id = selectedQueueItem();
        if (id == 0) return ui::info(this, Format::ru("Задание"), Format::ru("Выберите активное задание в очереди."));
        const auto& item = context_.studio().queries().orderItems().get(id);
        FormDialog dialog(Format::ru("Параметры и срок"), this);
        const auto* comment = dialog.addMemo(Format::ru("Бриф / параметры"), Format::qs(item.detail(DetailKey::kComment)));
        const auto* deadline = dialog.addText(Format::ru("Согласованный срок"), Format::qs(item.detail(DetailKey::kDeadline)));
        dialog.setApplier([this, id, comment, deadline]() {
            context_.orders().updateTaskBrief(id, Format::std8(comment->toPlainText()), Format::std8(deadline->text()));
        });
        if (dialog.exec() == QDialog::Accepted) emit dataChanged();
    });
    connect(assign, &QPushButton::clicked, this, &OrdersAdminPage::assign);
    connect(done, &QPushButton::clicked, this, &OrdersAdminPage::finish);
}

void OrdersAdminPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ADMIN) return;
    const Studio& st = context_.studio();
    const auto queue = context_.orders().queue();
    queue_->setRowCount(static_cast<int>(queue.size()));
    int row = 0;
    for (const OrderItem* item : queue) {
        const OrderItemData& d = item->data();
        ui::setCell(queue_, row, 0, QString::number(d.orderId), item->getId());
        ui::setCell(queue_, row, 1, Format::clientName(st, d.clientId));
        ui::setCell(queue_, row, 2, Format::itemTitle(*item));
        ui::setCell(queue_, row, 3, Format::itemDetails(st, *item));
        ui::setCell(queue_, row, 4, Format::engineerName(st, d.engineerId));
        ui::setCell(queue_, row, 5, Format::qs(context_.orders().statusText(*item, context_.now())));
        ++row;
    }
    queue_->resizeRowsToContents();

    const auto paid = context_.orders().allPaidItems();
    all_->setRowCount(static_cast<int>(paid.size()));
    row = 0;
    for (const OrderItem* item : paid) {
        const OrderItemData& d = item->data();
        ui::setCell(all_, row, 0, QString::number(d.orderId));
        ui::setCell(all_, row, 1, Format::dateTime(d.createdAt));
        ui::setCell(all_, row, 2, Format::clientName(st, d.clientId));
        ui::setCell(all_, row, 3, Format::itemTitle(*item));
        ui::setCell(all_, row, 4, Format::money(d.price) + (d.refundedAmount > 0.0 ? Format::ru(" (возврат %1)").arg(Format::money(d.refundedAmount)) : QString()));
        ui::setCell(all_, row, 5, Format::qs(context_.orders().statusText(*item, context_.now())));
        ++row;
    }
    all_->resizeRowsToContents();
}

int OrdersAdminPage::selectedQueueItem() const {
    const auto items = queue_->selectedItems();
    return items.isEmpty() ? 0 : queue_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void OrdersAdminPage::assign() {
    const int itemId = selectedQueueItem();
    if (itemId == 0) return ui::info(this, Format::ru("Очередь"), Format::ru("Выберите позицию в очереди."));
    const OrderItem& item = context_.studio().queries().orderItems().get(itemId);
    const Service& svc = context_.catalog().service(item.data().serviceId);
    std::vector<std::pair<QString, QVariant>> engineers;
    for (const SoundEngineer& e : context_.studio().queries().engineers()) {
        bool ok = true;
        for (Skill s : kAllSkills)
            if (svc.requiredSkills().has(s) && !e.hasSkill(s)) ok = false;
        if (ok) engineers.emplace_back(Format::ru("%1 (%2)").arg(Format::qs(e.getName()), Format::qs(e.getSkills().label())), e.getId());
    }
    if (engineers.empty()) return ui::info(this, Format::ru("Очередь"), Format::ru("Нет звукорежиссёра с нужными умениями: %1").arg(Format::qs(svc.requiredSkills().label())));
    FormDialog dlg(Format::ru("Исполнитель"), this);
    const auto* who = dlg.addCombo(Format::ru("Звукорежиссёр"), engineers);
    dlg.setApplier([this, &itemId, &who]() { context_.orders().assignExecutor(itemId, who->currentData().toInt()); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void OrdersAdminPage::finish() {
    const int itemId = selectedQueueItem();
    if (itemId == 0) return ui::info(this, Format::ru("Очередь"), Format::ru("Выберите позицию в очереди."));
    if (!ui::confirm(this, Format::ru("Завершение"), Format::ru("Отметить позицию выполненной?"))) return;
    if (ui::guarded(this, [this, &itemId]() { context_.orders().adminFinish(itemId, context_.now()); })) emit dataChanged();
}
