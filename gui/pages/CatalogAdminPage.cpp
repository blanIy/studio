#include "CatalogAdminPage.h"

#include <memory>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextEdit>
#include <QVBoxLayout>

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {

enum class Kind { HourlyRecording, HourlyRental, PerTrack, FixedBrief, FixedRelease };

QString modelText(const Service& s) {
    switch (s.model()) {
        using enum ServiceModel;
    case HOURLY: return Format::ru("Почасовая");
    case PER_TRACK: return Format::ru("За трек");
    case FIXED: return Format::ru("Фиксированная цена");
    }
    return QString();
}

struct SkillBoxes {
    QWidget* widget = nullptr;
    std::vector<std::pair<Skill, QCheckBox*>> boxes;
    SkillSet value() const {
        SkillSet set;
        for (const auto& [s, b] : boxes)
            if (b->isChecked()) set.add(s);
        return set;
    }
};

SkillBoxes makeSkillBoxes(QWidget* parent, const SkillSet& initial) {
    SkillBoxes out;
    out.widget = new QWidget(parent);
    auto* l = new QVBoxLayout(out.widget);
    l->setContentsMargins(0, 0, 0, 0);
    for (Skill s : kAllSkills) {
        auto* b = new QCheckBox(Format::qs(skillLabel(s)), out.widget);
        b->setChecked(initial.has(s));
        l->addWidget(b);
        out.boxes.emplace_back(s, b);
    }
    return out;
}

}  // namespace

CatalogAdminPage::CatalogAdminPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Каталог услуг"), Format::ru("Услуги, тарифы и порядок в каталоге. Новые услуги добавляются без перекомпиляции"), nullptr, this));
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    const auto add = [&](const QString& text, const QString& icon, const char* variant, auto slot) {
        auto* b = ui::iconButton(text, icon, variant, themeManager_, this);
        connect(b, &QPushButton::clicked, this, slot);
        bar->addWidget(b);
    };
    add(Format::ru("Создать услугу"), QStringLiteral("plus"), "primary", [this]() { createService(); });
    add(Format::ru("Изменить"), QStringLiteral("edit"), "secondary", [this]() { editService(); });
    add(Format::ru("Тарифы"), QStringLiteral("list"), "secondary", [this]() { editTariffs(); });
    add(Format::ru("Включить / выключить"), QStringLiteral("refresh"), "secondary", [this]() { toggleActive(); });
    add(Format::ru("Удалить"), QStringLiteral("trash"), "danger", [this]() { removeService(); });
    bar->addStretch(1);
    root->addLayout(barOwner.release());
    table_ = ui::table({ Format::ru("№"), Format::ru("Услуга"), Format::ru("Модель"), Format::ru("Тарифов"), Format::ru("Нужные умения"), Format::ru("Состояние") }, this);
    root->addWidget(table_, 1);
}

void CatalogAdminPage::refresh() {
    if (!context_.loggedIn() || context_.currentRole() != Role::ADMIN) return;
    const auto all = context_.catalog().allServices();
    table_->setRowCount(static_cast<int>(all.size()));
    int row = 0;
    for (const Service* s : all) {
        ui::setCell(table_, row, 0, QString::number(s->getSortOrder()), s->getId());
        ui::setCell(table_, row, 1, Format::qs(s->getName()));
        ui::setCell(table_, row, 2, modelText(*s));
        ui::setCell(table_, row, 3, QString::number(s->tariffs().size()));
        ui::setCell(table_, row, 4, Format::qs(s->requiredSkills().label()));
        QString state = s->isActive() ? Format::ru("в каталоге") : Format::ru("скрыта");
        if (s->isActive() && !s->isComplete()) state = Format::ru("нет тарифов");
        ui::setCell(table_, row, 5, state);
        ++row;
    }
}

int CatalogAdminPage::selectedId() const {
    const auto items = table_->selectedItems();
    return items.isEmpty() ? 0 : table_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void CatalogAdminPage::createService() {
    FormDialog dlg(Format::ru("Новая услуга"), this);
    const auto* kind = dlg.addCombo(Format::ru("Модель расчёта"), { { Format::ru("Почасовая: запись (зал + продюсер)"), static_cast<int>(Kind::HourlyRecording) },
                                                               { Format::ru("Почасовая: аренда зала"), static_cast<int>(Kind::HourlyRental) },
                                                               { Format::ru("За трек (с онлайн-вариантом)"), static_cast<int>(Kind::PerTrack) },
                                                               { Format::ru("Фиксированная цена: бриф"), static_cast<int>(Kind::FixedBrief) },
                                                               { Format::ru("Фиксированная цена: релиз"), static_cast<int>(Kind::FixedRelease) } });
    const auto* name = dlg.addText(Format::ru("Название"));
    const auto* shortText = dlg.addText(Format::ru("Кратко"));
    const auto* fullText = dlg.addMemo(Format::ru("Описание"));
    const auto* key = dlg.addText(Format::ru("Ключ картинки"), QString(), QStringLiteral("latin_name"));
    const auto* order = dlg.addInt(Format::ru("Порядок"), 0, 999, static_cast<int>(context_.catalog().allServices().size()) + 1);
    SkillBoxes skills = makeSkillBoxes(&dlg, SkillSet{});
    dlg.addWidget(Format::ru("Нужные умения"), skills.widget);
    dlg.addNote(Format::ru("Картинка услуги ищется в images/services/<ключ>.jpg. Услуга со ставкой за час берёт цену из зала, остальные — из тарифов."));
    dlg.setApplier([this, &name, &shortText, &fullText, &key, &order, &skills, &kind]() {
        ServiceDetails d;
        d.name = Format::std8(name->text());
        d.shortDescription = Format::std8(shortText->text());
        d.fullDescription = Format::std8(fullText->toPlainText());
        d.imageKey = Format::std8(key->text());
        d.sortOrder = order->value();
        d.requiredSkills = skills.value();
        switch (kind->currentData().toInt()) {
    using enum Kind;
        case static_cast<int>(HourlyRecording): context_.catalog().createHourlyService(d, HourlyMode::RECORDING); break;
        case static_cast<int>(HourlyRental): context_.catalog().createHourlyService(d, HourlyMode::RENTAL); break;
        case static_cast<int>(PerTrack): context_.catalog().createPerTrackService(d); break;
        case static_cast<int>(FixedBrief): context_.catalog().createFixedTariffService(d, WizardTemplate::BRIEF); break;
        default: context_.catalog().createFixedTariffService(d, WizardTemplate::RELEASE); break;
        }
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void CatalogAdminPage::editService() {
    const int id = selectedId();
    if (id == 0) return ui::info(this, Format::ru("Каталог"), Format::ru("Выберите услугу в таблице."));
    const Service& s = context_.catalog().service(id);
    FormDialog dlg(Format::ru("Услуга: %1").arg(Format::qs(s.getName())), this);
    const auto* name = dlg.addText(Format::ru("Название"), Format::qs(s.getName()));
    const auto* shortText = dlg.addText(Format::ru("Кратко"), Format::qs(s.getShortDescription()));
    const auto* fullText = dlg.addMemo(Format::ru("Описание"), Format::qs(s.getFullDescription()));
    const auto* key = dlg.addText(Format::ru("Ключ картинки"), Format::qs(s.getImageKey()));
    const auto* order = dlg.addInt(Format::ru("Порядок"), 0, 999, s.getSortOrder());
    SkillBoxes skills = makeSkillBoxes(&dlg, s.requiredSkills());
    dlg.addWidget(Format::ru("Нужные умения"), skills.widget);
    dlg.setApplier([this, &name, &shortText, &fullText, &key, &order, &skills, &id]() {
        ServiceDetails d;
        d.name = Format::std8(name->text());
        d.shortDescription = Format::std8(shortText->text());
        d.fullDescription = Format::std8(fullText->toPlainText());
        d.imageKey = Format::std8(key->text());
        d.sortOrder = order->value();
        d.requiredSkills = skills.value();
        context_.catalog().updateDetails(id, d);
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void CatalogAdminPage::toggleActive() {
    const int id = selectedId();
    if (id == 0) return;
    const bool active = context_.catalog().service(id).isActive();
    if (ui::guarded(this, [this, &id, &active]() { context_.catalog().setActive(id, !active); })) emit dataChanged();
}

void CatalogAdminPage::removeService() {
    const int id = selectedId();
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить услугу? Если по ней есть заказы, лучше скрыть её из каталога."))) return;
    if (ui::guarded(this, [this, &id]() { context_.catalog().removeService(id); })) emit dataChanged();
}

void CatalogAdminPage::editTariffs() {
    const int serviceId = selectedId();
    if (serviceId == 0) return ui::info(this, Format::ru("Каталог"), Format::ru("Выберите услугу в таблице."));
    if (context_.catalog().service(serviceId).model() == ServiceModel::HOURLY)
        return ui::info(this, Format::ru("Тарифы"), Format::ru("У почасовых услуг нет тарифов: цена задаётся в зале."));

    QDialog dlg(this);
    dlg.setWindowTitle(Format::ru("Тарифы: %1").arg(Format::qs(context_.catalog().service(serviceId).getName())));
    dlg.setMinimumSize(640, 400);
    auto* l = new QVBoxLayout(&dlg);
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    auto* add = ui::iconButton(Format::ru("Добавить"), QStringLiteral("plus"), "primary", themeManager_, &dlg);
    auto* edit = ui::iconButton(Format::ru("Изменить"), QStringLiteral("edit"), "secondary", themeManager_, &dlg);
    auto* del = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, &dlg);
    bar->addWidget(add);
    bar->addWidget(edit);
    bar->addWidget(del);
    bar->addStretch(1);
    l->addLayout(barOwner.release());
    auto* table = ui::table({ Format::ru("Тариф"), Format::ru("Цена"), Format::ru("Слот"), Format::ru("Зал"), Format::ru("Примечание") }, &dlg);
    l->addWidget(table, 1);

    const auto reload = [&]() {
        const Service& s = context_.catalog().service(serviceId);
        table->setRowCount(static_cast<int>(s.tariffs().size()));
        int row = 0;
        for (const Tariff& t : s.tariffs()) {
            ui::setCell(table, row, 0, Format::qs(t.name), t.id);
            ui::setCell(table, row, 1, Format::money(t.price));
            ui::setCell(table, row, 2, t.slotHours > 0.0 ? Format::hours(t.slotHours) : QStringLiteral("—"));
            ui::setCell(table, row, 3, t.slotRoomId != 0 ? Format::roomName(context_.studio(), t.slotRoomId) : QStringLiteral("—"));
            ui::setCell(table, row, 4, Format::qs(t.note));
            ++row;
        }
    };
    const auto selectedTariff = [&]() {
        const auto items = table->selectedItems();
        return items.isEmpty() ? 0 : table->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
    };
    const auto form = [this, serviceId, &dlg, &reload](int tariffId) {
        if (editTariff(serviceId, tariffId, &dlg)) {
            reload();
            emit dataChanged();
        }
    };
    connect(add, &QPushButton::clicked, &dlg, [&form]() { form(0); });
    connect(edit, &QPushButton::clicked, &dlg, [&selectedTariff, &form]() { if (const int id = selectedTariff(); id != 0) form(id); });
    connect(del, &QPushButton::clicked, &dlg, [this, &selectedTariff, &dlg, &serviceId, &reload]() {
        const int id = selectedTariff();
        if (id == 0) return;
        if (ui::guarded(&dlg, [this, &serviceId, &id]() { context_.catalog().removeTariff(serviceId, id); })) {
            reload();
            emit dataChanged();
        }
    });
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    l->addWidget(buttons);
    reload();
    dlg.exec();
}

bool CatalogAdminPage::editTariff(int serviceId, int tariffId, QWidget* parent) {
    Tariff t;
    if (tariffId != 0) t = context_.catalog().service(serviceId).tariff(tariffId);
    FormDialog f(tariffId == 0 ? Format::ru("Новый тариф") : Format::ru("Тариф"), parent);
    const auto* name = f.addText(Format::ru("Название"), Format::qs(t.name));
    const auto* price = f.addNumber(Format::ru("Цена"), 0.0, 100000.0, t.price, 2, QStringLiteral(" BYN"));
    const auto* note = f.addText(Format::ru("Примечание"), Format::qs(t.note));
    const auto* hours = f.addNumber(Format::ru("Слот в зале"), 0.0, 12.0, t.slotHours, 1, Format::ru(" ч (0 — без слота)"));
    std::vector<std::pair<QString, QVariant>> rooms{ { Format::ru("Зал выбирает клиент"), 0 } };
    for (const StudioRoom& r : context_.studio().queries().rooms()) rooms.emplace_back(Format::qs(r.getName()), r.getId());
    const auto* room = f.addCombo(Format::ru("Зал слота"), rooms, t.slotRoomId);
    f.setApplier([this, &t, &name, &price, &note, &hours, &room, &tariffId, &serviceId]() {
        Tariff out = t;
        out.name = Format::std8(name->text());
        out.price = price->value();
        out.note = Format::std8(note->text());
        out.slotHours = hours->value();
        out.slotRoomId = room->currentData().toInt();
        if (tariffId == 0) context_.catalog().addTariff(serviceId, out);
        else context_.catalog().updateTariff(serviceId, out);
    });
    return f.exec() == QDialog::Accepted;
}
