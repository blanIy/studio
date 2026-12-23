#include "UsersPage.h"

#include <memory>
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
#include "PasswordField.h"
#include "UiKit.h"

UsersPage::UsersPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Пользователи"), Format::ru("Учётные записи сотрудников и клиентов"), nullptr, this));
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    auto* add = ui::iconButton(Format::ru("Создать учётную запись"), QStringLiteral("plus"), "primary", themeManager_, this);
    auto* pass = ui::iconButton(Format::ru("Сменить пароль"), QStringLiteral("edit"), "secondary", themeManager_, this);
    auto* del = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, this);
    auto* demo = ui::iconButton(Format::ru("Загрузить демо-данные"), QStringLiteral("upload"), "secondary", themeManager_, this);
    bar->addWidget(add);
    bar->addWidget(pass);
    bar->addWidget(del);
    bar->addWidget(demo);
    bar->addStretch(1);
    root->addLayout(barOwner.release());
    table_ = ui::table({ Format::ru("Логин"), Format::ru("Роль"), Format::ru("Связан с"), Format::ru("Состояние") }, this);
    root->addWidget(table_, 1);
    connect(add, &QPushButton::clicked, this, &UsersPage::createAccount);
    connect(pass, &QPushButton::clicked, this, &UsersPage::resetPassword);
    connect(del, &QPushButton::clicked, this, &UsersPage::removeAccount);
    connect(demo, &QPushButton::clicked, this, &UsersPage::loadDemoData);
}

void UsersPage::refresh() {
    table_->setRowCount(0);
    int row = 0;
    const long long now = context_.now().toMinutes();
    for (const User& u : context_.studio().queries().users()) {
        table_->insertRow(row);
        ui::setCell(table_, row, 0, Format::qs(u.getLogin()), u.getId());
        ui::setCell(table_, row, 1, Format::roleName(u.getRole()));
        auto who = QStringLiteral("—");
        if (u.getRole() == Role::CLIENT) who = Format::clientName(context_.studio(), u.getLinkedPersonId());
        else if (u.getRole() == Role::ENGINEER) who = Format::engineerName(context_.studio(), u.getLinkedPersonId());
        ui::setCell(table_, row, 2, who);
        ui::setCell(table_, row, 3, u.getLockedUntilMinutes() > now ? Format::ru("Заблокирован после неудачных входов") : Format::ru("Активна"));
        ++row;
    }
}

int UsersPage::selectedId() const {
    const auto items = table_->selectedItems();
    return items.isEmpty() ? 0 : table_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void UsersPage::createAccount() {
    using enum Role;
    FormDialog dlg(Format::ru("Новая учётная запись"), this);
    const auto* login = dlg.addText(Format::ru("Логин"));
    auto* password = new PasswordField(themeManager_, &dlg);
    dlg.addWidget(Format::ru("Пароль"), password);
    const auto* role = dlg.addCombo(Format::ru("Роль"), { { Format::roleName(ENGINEER), static_cast<int>(ENGINEER) },
                                                    { Format::roleName(ADMIN), static_cast<int>(ADMIN) } });
    std::vector<std::pair<QString, QVariant>> engineers;
    for (const SoundEngineer& e : context_.studio().queries().engineers()) engineers.emplace_back(Format::qs(e.getName()), e.getId());
    const auto* person = dlg.addCombo(Format::ru("Звукорежиссёр"), engineers);
    dlg.addNote(Format::ru("Для администратора звукорежиссёр не выбирается. Учётные записи клиентов создаются при их регистрации."));
    dlg.setApplier([this, &role, &person, &login, &password]() {
        const auto r = static_cast<Role>(role->currentData().toInt());
        const int personId = r == ENGINEER ? person->currentData().toInt() : 0;
        context_.auth().createStaffAccount(Format::std8(login->text()), Format::std8(password->text()), r, personId);
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
    password->clear();
}

void UsersPage::resetPassword() {
    const int id = selectedId();
    if (id == 0) return ui::info(this, Format::ru("Пользователи"), Format::ru("Выберите учётную запись."));
    FormDialog dlg(Format::ru("Новый пароль"), this);
    auto* password = new PasswordField(themeManager_, &dlg);
    dlg.addWidget(Format::ru("Пароль"), password);
    dlg.setApplier([this, &id, &password]() { context_.admin().resetPassword(id, Format::std8(password->text())); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
    password->clear();
}

void UsersPage::removeAccount() {
    const int id = selectedId();
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранную учётную запись?"))) return;
    if (ui::guarded(this, [this, &id]() { context_.admin().removeUser(id); })) emit dataChanged();
}

void UsersPage::loadDemoData() {
    if (!ui::confirm(this, Format::ru("Демо-данные"),
                     Format::ru("Добавить в базу 10 клиентов, 4 звукорежиссёров, 3 продюсеров, зал C, оборудование и около 40 заказов?\n"
                                "Существующие данные не удаляются. Пароль всех новых учётных записей: Studio#2026."))) return;
    ExtendedSeedResult res;
    if (!ui::guarded(this, [this, &res]() { res = context_.seedExtendedDemo(); })) return;
    if (!res.added) return ui::info(this, Format::ru("Демо-данные"), Format::ru("Расширенные демо-данные уже были загружены."));
    ui::info(this, Format::ru("Демо-данные"),
             Format::ru("Добавлено: клиентов %1, звукорежиссёров %2, продюсеров %3, заказов %4. Пропущено позиций: %5.")
                 .arg(res.clients).arg(res.engineers).arg(res.producers).arg(res.orders).arg(res.skipped));
    emit dataChanged();
}
