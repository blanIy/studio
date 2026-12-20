#include "MyBookingsPage.h"

#include <algorithm>

#include <QHeaderView>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {

enum Column { ColTime, ColKind, ColRoom, ColEngineer, ColStatus, ColNote };

QString statusText(SessionStatus s) {
    switch (s) {
    case SessionStatus::PLANNED: return Format::ru("Запланирована");
    case SessionStatus::CONFIRMED: return Format::ru("Подтверждена");
    case SessionStatus::CANCELLED: return Format::ru("Отменена");
    }
    return QString();
}

}  // namespace

MyBookingsPage::MyBookingsPage(AppContext& context, QWidget* parent) : PageBase(parent), context_(context) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    const QString address = QString::fromUtf8(branding::kAddress.data(), static_cast<int>(branding::kAddress.size()));
    root->addWidget(new PageHeader(Format::ru("Мои записи"), Format::ru("Адрес студии: %1").arg(address), nullptr, this));
    table_ = ui::table({ Format::ru("Время"), Format::ru("Сеанс"), Format::ru("Зал"), Format::ru("Звукорежиссёр"), Format::ru("Статус"),
                         Format::ru("Примечание") }, this);
    table_->horizontalHeader()->setSectionResizeMode(ColNote, QHeaderView::Stretch);
    root->addWidget(table_, 1);
}

void MyBookingsPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::CLIENT) return;
    const int clientId = context_.currentPersonId();
    std::vector<const Session*> mine;
    for (const auto& s : context_.studio().sessions())
        if (s->clientId() == clientId) mine.push_back(s.get());
    std::sort(mine.begin(), mine.end(), [](const Session* a, const Session* b) { return a->start() > b->start(); });

    table_->setRowCount(static_cast<int>(mine.size()));
    int row = 0;
    for (const Session* s : mine) {
        ui::setCell(table_, row, ColTime, Format::dateTime(s->start()) + QStringLiteral(" – ") + Format::timeOnly(s->end()));
        ui::setCell(table_, row, ColKind, Format::sessionTitle(*s));
        ui::setCell(table_, row, ColRoom, Format::roomName(context_.studio(), s->roomId()));
        ui::setCell(table_, row, ColEngineer, Format::engineerName(context_.studio(), s->engineerId()));
        ui::setCell(table_, row, ColStatus, statusText(s->status()));
        ui::setCell(table_, row, ColNote, Format::qs(s->adminNote()));
        ++row;
    }
    table_->resizeRowsToContents();
}
