#include "EquipmentPage.h"

#include <memory>
#include <functional>

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {
constexpr double kMaxRate = 1000.0;
}

EquipmentPage::EquipmentPage(AppContext& context, ThemeManager& themeManager, bool adminMode, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager), adminMode_(adminMode) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(adminMode ? Format::ru("Залы и оборудование") : Format::ru("Оборудование"),
                                   adminMode ? Format::ru("Цены залов, склад, установка и ремонт оборудования")
                                             : Format::ru("Если техника вышла из строя, сообщите об этом: студия сама перенесёт затронутые сеансы"),
                                   nullptr, this));
    if (adminMode) {
        auto* tabs = new QTabWidget(this);
        tabs->addTab(buildRoomsTab(), Format::ru("Залы"));
        tabs->addTab(buildEquipmentTab(), Format::ru("Оборудование"));
        root->addWidget(tabs, 1);
    }
    else {
        root->addWidget(buildEquipmentTab(), 1);
    }
}

QWidget* EquipmentPage::buildEquipmentTab() {
    auto* page = new QWidget(this);
    auto* l = new QVBoxLayout(page);
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    const auto addBtn = [&](const QString& text, const QString& icon, const char* variant, auto slot) {
        auto* b = ui::iconButton(text, icon, variant, themeManager_, page);
        connect(b, &QPushButton::clicked, this, slot);
        bar->addWidget(b);
    };
    addBtn(Format::ru("Сообщить о поломке"), QStringLiteral("zap"), adminMode_ ? "secondary" : "primary", [this]() { reportBroken(); });
    if (adminMode_) {
        addBtn(Format::ru("Добавить"), QStringLiteral("plus"), "primary", [this]() { addEquipment(); });
        addBtn(Format::ru("Установить в зал"), QStringLiteral("chevron-right"), "secondary", [this]() { install(); });
        addBtn(Format::ru("Снять с зала"), QStringLiteral("x"), "secondary", [this]() { uninstall(); });
        addBtn(Format::ru("Отремонтировано"), QStringLiteral("tool"), "secondary", [this]() { repair(); });
        addBtn(Format::ru("Удалить"), QStringLiteral("trash"), "danger", [this]() { removeEquipment(); });
    }
    bar->addStretch(1);
    l->addLayout(barOwner.release());
    equipment_ = ui::table({ Format::ru("Модель"), Format::ru("Тип"), Format::ru("Аренда"), Format::ru("Критичное"), Format::ru("Состояние"), Format::ru("Где") }, page);
    l->addWidget(equipment_, 1);
    return page;
}

QWidget* EquipmentPage::buildRoomsTab() {
    auto* page = new QWidget(this);
    auto* l = new QVBoxLayout(page);
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    auto* add = ui::iconButton(Format::ru("Добавить зал"), QStringLiteral("plus"), "primary", themeManager_, page);
    auto* rates = ui::iconButton(Format::ru("Изменить цены"), QStringLiteral("edit"), "secondary", themeManager_, page);
    auto* del = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, page);
    connect(add, &QPushButton::clicked, this, [this]() { addRoom(); });
    connect(rates, &QPushButton::clicked, this, [this]() { editRoomRates(); });
    connect(del, &QPushButton::clicked, this, [this]() { removeRoom(); });
    bar->addWidget(add);
    bar->addWidget(rates);
    bar->addWidget(del);
    bar->addStretch(1);
    l->addLayout(barOwner.release());
    rooms_ = ui::table({ Format::ru("Зал"), Format::ru("Запись, в час"), Format::ru("Аренда, в час"), Format::ru("Оборудование") }, page);
    l->addWidget(rooms_, 1);
    return page;
}

int EquipmentPage::selectedId(const QTableWidget* table) const {
    const auto items = table->selectedItems();
    return items.isEmpty() ? 0 : table->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void EquipmentPage::run(const std::function<void()>& action) {
    if (ui::guarded(this, action)) emit dataChanged();
}

void EquipmentPage::refresh() {
    if (!context_.loggedIn()) return;
    equipment_->setRowCount(0);
    int row = 0;
    for (const Equipment& e : context_.studio().queries().equipment()) {
        equipment_->insertRow(row);
        const int roomId = context_.studio().schedule().roomOfEquipment(e.getId());
        ui::setCell(equipment_, row, 0, Format::qs(e.getModel()), e.getId());
        ui::setCell(equipment_, row, 1, Format::qs(typeLabel(e.getType())));
        ui::setCell(equipment_, row, 2, e.getRentalFee() > 0.0 ? Format::money(e.getRentalFee()) : QStringLiteral("—"));
        ui::setCell(equipment_, row, 3, e.isCritical() ? Format::ru("да") : Format::ru("нет"));
        ui::setCell(equipment_, row, 4, e.isWorking() ? Format::ru("исправно") : Format::ru("неисправно"));
        ui::setCell(equipment_, row, 5, roomId == 0 ? Format::ru("склад") : Format::roomName(context_.studio(), roomId));
        ++row;
    }
    if (rooms_ == nullptr) return;
    rooms_->setRowCount(0);
    row = 0;
    for (const StudioRoom& r : context_.studio().queries().rooms()) {
        rooms_->insertRow(row);
        ui::setCell(rooms_, row, 0, Format::qs(r.getName()), r.getId());
        ui::setCell(rooms_, row, 1, Format::money(r.getRecordingRatePerHour()));
        ui::setCell(rooms_, row, 2, Format::money(r.getRentalRatePerHour()));
        ui::setCell(rooms_, row, 3, QString::number(r.equipmentIds().size()));
        ++row;
    }
}

void EquipmentPage::reportBroken() {
    const int id = selectedId(equipment_);
    if (id == 0) return ui::info(this, Format::ru("Оборудование"), Format::ru("Выберите единицу оборудования в таблице."));
    if (const Equipment& eq = context_.studio().queries().equipment().get(id);
        !ui::confirm(this, Format::ru("Поломка"), Format::ru("Сообщить, что «%1» вышло из строя?").arg(Format::qs(eq.getModel())))) {
        return;
    }
    FailureReport report;
    if (!ui::guarded(this, [this, &report, &id]() { report = context_.failures().reportBroken(id, context_.now()); })) {
        return;
    }
    emit dataChanged();
    QStringList lines;
    lines << Format::ru("Затронуто сеансов: %1").arg(report.sessionsAffected);
    for (const FailureAction& a : report.actions) lines << QStringLiteral("• ") + Format::qs(a.text);
    ui::info(this, Format::ru("Сообщение о поломке принято"), lines.join(QLatin1Char('\n')));
}

void EquipmentPage::addEquipment() {
    using enum EquipmentType;
    FormDialog dlg(Format::ru("Новое оборудование"), this);
    const auto* model = dlg.addText(Format::ru("Модель"));
    const auto* type = dlg.addCombo(Format::ru("Тип"), { { Format::qs(typeLabel(MIC)), static_cast<int>(MIC) },
                                                    { Format::qs(typeLabel(CONSOLE)), static_cast<int>(CONSOLE) },
                                                    { Format::qs(typeLabel(INSTRUMENT)), static_cast<int>(INSTRUMENT) },
                                                    { Format::qs(typeLabel(MONITOR)), static_cast<int>(MONITOR) } });
    const auto* fee = dlg.addNumber(Format::ru("Аренда за сеанс"), 0.0, kMaxRate, 0.0, 2, QStringLiteral(" BYN"));
    const auto* critical = dlg.addCheck(Format::ru("Критичное"), Format::ru("Без него сеанс невозможен"), false);
    dlg.setApplier([this, &model, &type, &fee, &critical]() {
        context_.admin().addEquipment(Format::std8(model->text()), static_cast<EquipmentType>(type->currentData().toInt()), fee->value(), critical->isChecked());
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void EquipmentPage::install() {
    const int id = selectedId(equipment_);
    if (id == 0) return ui::info(this, Format::ru("Оборудование"), Format::ru("Выберите оборудование в таблице."));
    std::vector<std::pair<QString, QVariant>> rooms;
    for (const StudioRoom& r : context_.studio().queries().rooms()) rooms.emplace_back(Format::qs(r.getName()), r.getId());
    FormDialog dlg(Format::ru("Установить в зал"), this);
    const auto* room = dlg.addCombo(Format::ru("Зал"), rooms);
    dlg.setApplier([this, &room, &id]() { context_.admin().installEquipment(room->currentData().toInt(), id); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void EquipmentPage::uninstall() {
    const int id = selectedId(equipment_);
    if (id == 0) return;
    const int roomId = context_.studio().schedule().roomOfEquipment(id);
    if (roomId == 0) return ui::info(this, Format::ru("Оборудование"), Format::ru("Оборудование уже на складе."));
    run([this, &roomId, &id]() { context_.admin().uninstallEquipment(roomId, id); });
}

void EquipmentPage::repair() {
    const int id = selectedId(equipment_);
    if (id == 0) return;
    run([this, &id]() { context_.admin().repairEquipment(id); });
}

void EquipmentPage::removeEquipment() {
    const int id = selectedId(equipment_);
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранное оборудование?"))) return;
    run([this, &id]() { context_.admin().removeEquipment(id); });
}

void EquipmentPage::addRoom() {
    FormDialog dlg(Format::ru("Новый зал"), this);
    const auto* name = dlg.addText(Format::ru("Название"));
    const auto* rec = dlg.addNumber(Format::ru("Запись, в час"), 0.0, kMaxRate, 60.0, 2, QStringLiteral(" BYN"));
    const auto* rent = dlg.addNumber(Format::ru("Аренда, в час"), 0.0, kMaxRate, 45.0, 2, QStringLiteral(" BYN"));
    dlg.setApplier([this, &name, &rec, &rent]() { context_.admin().addRoom(Format::std8(name->text()), rec->value(), rent->value()); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void EquipmentPage::editRoomRates() {
    const int id = selectedId(rooms_);
    if (id == 0) return ui::info(this, Format::ru("Залы"), Format::ru("Выберите зал в таблице."));
    const StudioRoom& r = context_.studio().queries().rooms().get(id);
    FormDialog dlg(Format::ru("Цены: %1").arg(Format::qs(r.getName())), this);
    const auto* rec = dlg.addNumber(Format::ru("Запись, в час"), 0.0, kMaxRate, r.getRecordingRatePerHour(), 2, QStringLiteral(" BYN"));
    const auto* rent = dlg.addNumber(Format::ru("Аренда, в час"), 0.0, kMaxRate, r.getRentalRatePerHour(), 2, QStringLiteral(" BYN"));
    dlg.setApplier([this, &id, &rec, &rent]() { context_.admin().updateRoomRates(id, rec->value(), rent->value()); });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void EquipmentPage::removeRoom() {
    const int id = selectedId(rooms_);
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранный зал?"))) return;
    run([this, &id]() { context_.admin().removeRoom(id); });
}
