#include "TasksPage.h"

#include <memory>
#include <QHBoxLayout>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

TasksPage::TasksPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Мои задания"), Format::ru("Заказы без времени в студии: сведение, мастеринг, тексты, биты, дистрибуция"), nullptr, this));
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    auto* start = ui::iconButton(Format::ru("Взять в работу"), QStringLiteral("play"), "secondary", themeManager_, this);
    auto* done = ui::iconButton(Format::ru("Завершить"), QStringLiteral("check"), "primary", themeManager_, this);
    bar->addWidget(start);
    bar->addWidget(done);
    bar->addStretch(1);
    root->addLayout(barOwner.release());
    table_ = ui::table({ Format::ru("Заказ"), Format::ru("Клиент"), Format::ru("Услуга"), Format::ru("Параметры"), Format::ru("Срок"), Format::ru("Статус") }, this);
    root->addWidget(table_, 1);
    connect(start, &QPushButton::clicked, this, [this]() {
        const int id = selectedId();
        if (id == 0) return ui::info(this, Format::ru("Задания"), Format::ru("Выберите задание в таблице."));
        if (ui::guarded(this, [this, &id]() { context_.orders().startWork(id); })) emit dataChanged();
    });
    connect(done, &QPushButton::clicked, this, [this]() {
        const int id = selectedId();
        if (id == 0) return ui::info(this, Format::ru("Задания"), Format::ru("Выберите задание в таблице."));
        if (ui::guarded(this, [this, &id]() { context_.orders().finishWork(id, context_.now()); })) emit dataChanged();
    });
}

void TasksPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ENGINEER) return;
    const auto tasks = context_.orders().myTasks();
    table_->setRowCount(static_cast<int>(tasks.size()));
    int row = 0;
    for (const OrderItem* item : tasks) {
        const OrderItemData& d = item->data();
        ui::setCell(table_, row, 0, QString::number(d.orderId), item->getId());
        ui::setCell(table_, row, 1, Format::clientName(context_.studio(), d.clientId));
        ui::setCell(table_, row, 2, Format::itemTitle(*item));
        ui::setCell(table_, row, 3, Format::itemDetails(context_.studio(), *item));
        ui::setCell(table_, row, 4, (item->detail(DetailKey::kDeadline).empty() ? Format::ru("Не согласован") : Format::qs(item->detail(DetailKey::kDeadline))));
        ui::setCell(table_, row, 5, Format::qs(context_.orders().statusText(*item, context_.now())));
        ++row;
    }
    table_->resizeRowsToContents();
}

int TasksPage::selectedId() const {
    const auto items = table_->selectedItems();
    return items.isEmpty() ? 0 : table_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}
