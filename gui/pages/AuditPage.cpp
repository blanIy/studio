#include "AuditPage.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {
constexpr std::size_t kLimit = 500;
}

AuditPage::AuditPage(AppContext& context, QWidget* parent) : PageBase(parent), context_(context) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Журнал действий"), Format::ru("Последние 500 записей, новые сверху"), nullptr, this));
    auto* bar = new QHBoxLayout();
    category_ = new QComboBox(this);
    category_->addItem(Format::ru("Все категории"), -1);
    for (AuditCategory c : { AuditCategory::ACCOUNT, AuditCategory::PEOPLE, AuditCategory::EQUIPMENT, AuditCategory::CATALOG, AuditCategory::ORDERS,
                             AuditCategory::PAYMENT, AuditCategory::SESSIONS, AuditCategory::PROJECTS, AuditCategory::FAILURE, AuditCategory::OTHER })
        category_->addItem(Format::qs(auditCategoryLabel(c)), static_cast<int>(c));
    text_ = new QLineEdit(this);
    text_->setPlaceholderText(Format::ru("Поиск по тексту"));
    actor_ = new QLineEdit(this);
    actor_->setPlaceholderText(Format::ru("Кто выполнил"));
    bar->addWidget(category_);
    bar->addWidget(text_, 1);
    bar->addWidget(actor_, 1);
    root->addLayout(bar);
    table_ = ui::table({ Format::ru("Время"), Format::ru("Кто"), Format::ru("Категория"), Format::ru("Событие") }, this);
    // Таблица до 500 строк: режим ResizeToContents пересчитывал бы ширину всех строк при каждой добавленной ячейке
    // (сотни тысяч замеров текста), и программа зависала. Ширины задаём вручную, перенос слов отключаем.
    table_->setWordWrap(false);
    table_->setTextElideMode(Qt::ElideRight);
    table_->verticalHeader()->setDefaultSectionSize(34);
    table_->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    auto* header = table_->horizontalHeader();
    header->setSectionResizeMode(QHeaderView::Interactive);
    header->setStretchLastSection(true);
    table_->setColumnWidth(0, 150);
    table_->setColumnWidth(1, 170);
    table_->setColumnWidth(2, 150);
    root->addWidget(table_, 1);
    connect(category_, &QComboBox::currentIndexChanged, this, &AuditPage::refresh);
    connect(text_, &QLineEdit::textChanged, this, &AuditPage::refresh);
    connect(actor_, &QLineEdit::textChanged, this, &AuditPage::refresh);
}

void AuditPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ADMIN) return;
    AuditFilter f;
    if (category_->currentData().toInt() >= 0) f.category = static_cast<AuditCategory>(category_->currentData().toInt());
    f.textContains = Format::std8(text_->text());
    f.actorContains = Format::std8(actor_->text());
    f.limit = kLimit;
    std::vector<const AuditEntry*> entries;
    if (!ui::guarded(this, [this, &entries, &f]() { entries = context_.audit().entries(f); })) return;
    table_->setUpdatesEnabled(false);
    table_->setRowCount(static_cast<int>(entries.size()));
    int row = 0;
    for (const AuditEntry* e : entries) {
        ui::setCell(table_, row, 0, Format::dateTime(e->getTime()));
        ui::setCell(table_, row, 1, Format::qs(e->getActor()));
        ui::setCell(table_, row, 2, Format::qs(auditCategoryLabel(e->getCategory())));
        ui::setCell(table_, row, 3, Format::qs(e->getText()));
        ++row;
    }
    table_->setUpdatesEnabled(true);
}
