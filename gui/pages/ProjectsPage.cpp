#include "ProjectsPage.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

ProjectsPage::ProjectsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Проекты"), Format::ru("Проект создаётся при заказе записи; этапы: демо, запись, сведение, мастеринг"), nullptr, this));
    bar_ = new QWidget(this);
    auto* bar = new QHBoxLayout(bar_);
    bar->setContentsMargins(0, 0, 0, 0);
    auto* add = ui::iconButton(Format::ru("Новый проект"), QStringLiteral("plus"), "primary", themeManager_, bar_);
    auto* next = ui::iconButton(Format::ru("Следующий этап"), QStringLiteral("chevron-right"), "secondary", themeManager_, bar_);
    auto* del = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, bar_);
    bar->addWidget(add);
    bar->addWidget(next);
    bar->addWidget(del);
    bar->addStretch(1);
    root->addWidget(bar_);
    table_ = ui::table({ Format::ru("Проект"), Format::ru("Жанр"), Format::ru("Клиент"), Format::ru("Этап"), Format::ru("Треков") }, this);
    root->addWidget(table_, 1);
    connect(add, &QPushButton::clicked, this, &ProjectsPage::createProject);
    connect(next, &QPushButton::clicked, this, &ProjectsPage::advance);
    connect(del, &QPushButton::clicked, this, &ProjectsPage::removeProject);
    del->setVisible(false);
    del->setProperty("adminOnly", true);
}

void ProjectsPage::refresh() {
    if (!context_.loggedIn()) return;
    const Role role = context_.currentRole();
    bar_->setVisible(role != Role::CLIENT);
    for (auto* b : bar_->findChildren<QPushButton*>())
        if (b->property("adminOnly").toBool()) b->setVisible(role == Role::ADMIN);

    std::vector<const Project*> list;
    if (role == Role::CLIENT) list = context_.studio().queries().projectsOfClient(context_.currentPersonId());
    else if (role == Role::ENGINEER) list = context_.studio().queries().projectsOfEngineer(context_.currentPersonId());
    else
        for (const Project& p : context_.studio().queries().projects()) list.push_back(&p);

    table_->setRowCount(static_cast<int>(list.size()));
    int row = 0;
    for (const Project* p : list) {
        std::size_t tracks = 0;
        for (const Track& t : context_.studio().queries().tracks())
            if (t.getProjectId() == p->getId()) ++tracks;
        ui::setCell(table_, row, 0, Format::qs(p->getTitle()), p->getId());
        ui::setCell(table_, row, 1, Format::qs(p->getGenre()));
        ui::setCell(table_, row, 2, Format::clientName(context_.studio(), p->getClientId()));
        ui::setCell(table_, row, 3, Format::qs(statusLabel(p->getStatus())));
        ui::setCell(table_, row, 4, QString::number(tracks));
        ++row;
    }
}

int ProjectsPage::selectedId() const {
    const auto items = table_->selectedItems();
    return items.isEmpty() ? 0 : table_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void ProjectsPage::createProject() {
    std::vector<std::pair<QString, QVariant>> clients;
    for (const Client& c : context_.studio().queries().clients()) clients.emplace_back(Format::qs(c.getName()), c.getId());
    FormDialog dlg(Format::ru("Новый проект"), this);
    const auto* client = dlg.addCombo(Format::ru("Клиент"), clients);
    const auto* title = dlg.addText(Format::ru("Название"));
    const auto* genre = dlg.addText(Format::ru("Жанр"));
    dlg.setApplier([this, &client, &title, &genre]() { context_.admin().createProject(client->currentData().toInt(), Format::std8(title->text()), Format::std8(genre->text())); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void ProjectsPage::advance() {
    const int id = selectedId();
    if (id == 0) return ui::info(this, Format::ru("Проекты"), Format::ru("Выберите проект в таблице."));
    const ProjectStatus current = context_.studio().queries().projects().get(id).getStatus();
    if (current == ProjectStatus::MASTERED) return ui::info(this, Format::ru("Проекты"), Format::ru("Проект уже на финальном этапе."));
    const auto next = static_cast<ProjectStatus>(static_cast<int>(current) + 1);
    if (ui::guarded(this, [this, &id, &next]() { context_.admin().advanceProject(id, next); })) emit dataChanged();
}

void ProjectsPage::removeProject() {
    const int id = selectedId();
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить проект? Это возможно только без треков."))) return;
    if (ui::guarded(this, [this, &id]() { context_.admin().removeProject(id); })) emit dataChanged();
}
