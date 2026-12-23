#include "StaffPage.h"

#include <memory>
#include <functional>

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {
constexpr double kMaxPay = 1000.0;
}

StaffPage::StaffPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Клиенты и персонал"),
                                   Format::ru("Скидки клиентов, ставки и проценты звукорежиссёров, продюсеры"), nullptr, this));
    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildTab(clients_, 5, false, {}, [this]() { editClient(); }, [this]() { removeClient(); }), Format::ru("Клиенты"));
    tabs->addTab(buildTab(engineers_, 6, true, [this]() { editEngineer(true); }, [this]() { editEngineer(false); }, [this]() { removeEngineer(); }),
                 Format::ru("Звукорежиссёры"));
    tabs->addTab(buildTab(producers_, 4, true, [this]() { editProducer(true); }, [this]() { editProducer(false); }, [this]() { removeProducer(); }),
                 Format::ru("Продюсеры"));
    root->addWidget(tabs, 1);
    clients_->setHorizontalHeaderLabels({ Format::ru("Имя"), Format::ru("Телефон"), Format::ru("Почта"), Format::ru("Группа"), Format::ru("Скидка") });
    engineers_->setHorizontalHeaderLabels({ Format::ru("Имя"), Format::ru("Телефон"), Format::ru("Умения"), Format::ru("Ставка в час"),
                                            Format::ru("За трек"), Format::ru("Опыт, лет") });
    producers_->setHorizontalHeaderLabels({ Format::ru("Имя"), Format::ru("Телефон"), Format::ru("Жанр"), Format::ru("Ставка в час") });
}

QWidget* StaffPage::buildTab(QTableWidget*& table, int columns, bool canAdd, const std::function<void()>& add, const std::function<void()>& edit,
                             const std::function<void()>& remove) {
    auto* page = new QWidget(this);
    auto* l = new QVBoxLayout(page);
    auto barOwner = std::make_unique<QHBoxLayout>();
    auto* bar = barOwner.get();
    if (canAdd) {
        auto* b = ui::iconButton(Format::ru("Добавить"), QStringLiteral("plus"), "primary", themeManager_, page);
        connect(b, &QPushButton::clicked, this, add);
        bar->addWidget(b);
    }
    auto* e = ui::iconButton(Format::ru("Изменить"), QStringLiteral("edit"), "secondary", themeManager_, page);
    auto* d = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, page);
    connect(e, &QPushButton::clicked, this, edit);
    connect(d, &QPushButton::clicked, this, remove);
    bar->addWidget(e);
    bar->addWidget(d);
    bar->addStretch(1);
    l->addLayout(barOwner.release());
    table = ui::table(QStringList(), page);
    table->setColumnCount(columns);
    l->addWidget(table, 1);
    return page;
}

int StaffPage::selectedId(const QTableWidget* table) const {
    const auto items = table->selectedItems();
    if (items.isEmpty()) return 0;
    return table->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void StaffPage::run(const std::function<void()>& action) {
    if (ui::guarded(this, action)) {
        emit dataChanged();
    }
}

void StaffPage::refresh() {
    fillClients();
    fillEngineers();
    fillProducers();
}

void StaffPage::fillClients() {
    clients_->setRowCount(0);
    int row = 0;
    for (const Client& c : context_.studio().queries().clients()) {
        clients_->insertRow(row);
        ui::setCell(clients_, row, 0, Format::qs(c.getName()), c.getId());
        ui::setCell(clients_, row, 1, Format::qs(c.getPhone()));
        ui::setCell(clients_, row, 2, Format::qs(c.getEmail()));
        ui::setCell(clients_, row, 3, Format::qs(c.getBandName()));
        ui::setCell(clients_, row, 4, Format::percent(c.getDiscountPercent()));
        ++row;
    }
}

void StaffPage::fillEngineers() {
    engineers_->setRowCount(0);
    int row = 0;
    for (const SoundEngineer& e : context_.studio().queries().engineers()) {
        engineers_->insertRow(row);
        ui::setCell(engineers_, row, 0, Format::qs(e.getName()), e.getId());
        ui::setCell(engineers_, row, 1, Format::qs(e.getPhone()));
        ui::setCell(engineers_, row, 2, Format::qs(e.getSkills().label()));
        ui::setCell(engineers_, row, 3, Format::money(e.getPayRatePerHour()));
        ui::setCell(engineers_, row, 4, Format::percent(e.getPerTrackPercent()));
        ui::setCell(engineers_, row, 5, QString::number(e.getExperienceYears()));
        ++row;
    }
}

void StaffPage::fillProducers() {
    producers_->setRowCount(0);
    int row = 0;
    for (const Producer& p : context_.studio().queries().producers()) {
        producers_->insertRow(row);
        ui::setCell(producers_, row, 0, Format::qs(p.getName()), p.getId());
        ui::setCell(producers_, row, 1, Format::qs(p.getPhone()));
        ui::setCell(producers_, row, 2, Format::qs(p.getGenreFocus()));
        ui::setCell(producers_, row, 3, Format::money(p.getHourlyRate()));
        ++row;
    }
}

void StaffPage::editClient() {
    const int id = selectedId(clients_);
    if (id == 0) return ui::info(this, Format::ru("Клиенты"), Format::ru("Выберите клиента в таблице."));
    const Client& c = context_.studio().queries().clients().get(id);
    FormDialog dlg(Format::ru("Клиент: %1").arg(Format::qs(c.getName())), this);
    const auto* name = dlg.addText(Format::ru("Имя"), Format::qs(c.getName()));
    const auto* phone = dlg.addText(Format::ru("Телефон"), Format::qs(c.getPhone()));
    const auto* email = dlg.addText(Format::ru("Почта"), Format::qs(c.getEmail()));
    const auto* band = dlg.addText(Format::ru("Группа"), Format::qs(c.getBandName()));
    const auto* discount = dlg.addNumber(Format::ru("Скидка"), 0.0, 50.0, c.getDiscountPercent(), 1, QStringLiteral(" %"));
    dlg.setApplier([this, &id, &name, &phone, &email, &band, &discount]() {
        context_.admin().updateClient(id, Format::std8(name->text()), Format::std8(phone->text()), Format::std8(email->text()),
                                      Format::std8(band->text()), discount->value());
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void StaffPage::removeClient() {
    const int id = selectedId(clients_);
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление клиента"), Format::ru("Удалить выбранного клиента вместе с учётной записью?"))) return;
    run([this, &id]() { context_.admin().removeClient(id); });
}

void StaffPage::editEngineer(bool createNew) {
    const int id = createNew ? 0 : selectedId(engineers_);
    if (!createNew && id == 0) return ui::info(this, Format::ru("Звукорежиссёры"), Format::ru("Выберите звукорежиссёра в таблице."));
    EngineerForm f;
    if (!createNew) {
        const SoundEngineer& e = context_.studio().queries().engineers().get(id);
        f = EngineerForm{ e.getName(), e.getPhone(), e.getEmail(), e.getSkills(), e.getPayRatePerHour(), e.getPerTrackPercent(), e.getExperienceYears() };
    }
    FormDialog dlg(createNew ? Format::ru("Новый звукорежиссёр") : Format::ru("Звукорежиссёр"), this);
    const auto* name = dlg.addText(Format::ru("Имя"), Format::qs(f.name));
    const auto* phone = dlg.addText(Format::ru("Телефон"), Format::qs(f.phone), QStringLiteral("+375291234567"));
    const auto* email = dlg.addText(Format::ru("Почта"), Format::qs(f.email));
    std::vector<std::pair<Skill, QCheckBox*>> boxes;
    auto* skillsBox = new QWidget(&dlg);
    auto* sl = new QVBoxLayout(skillsBox);
    sl->setContentsMargins(0, 0, 0, 0);
    for (Skill s : kAllSkills) {
        auto* b = new QCheckBox(Format::qs(skillLabel(s)), skillsBox);
        b->setChecked(f.skills.has(s));
        sl->addWidget(b);
        boxes.emplace_back(s, b);
    }
    dlg.addWidget(Format::ru("Умения"), skillsBox);
    const auto* rate = dlg.addNumber(Format::ru("Ставка в час"), 0.0, kMaxPay, f.payRatePerHour, 2, QStringLiteral(" BYN"));
    const auto* percent = dlg.addNumber(Format::ru("Процент за трек"), 0.0, 100.0, f.perTrackPercent, 1, QStringLiteral(" %"));
    const auto* exp = dlg.addInt(Format::ru("Опыт, лет"), 0, 60, f.experienceYears);
    dlg.setApplier([this, &name, &phone, &email, &boxes, &rate, &percent, &exp, &createNew, &id]() {
        EngineerForm out;
        out.name = Format::std8(name->text());
        out.phone = Format::std8(phone->text());
        out.email = Format::std8(email->text());
        for (const auto& [s, b] : boxes)
            if (b->isChecked()) out.skills.add(s);
        out.payRatePerHour = rate->value();
        out.perTrackPercent = percent->value();
        out.experienceYears = exp->value();
        if (createNew) context_.admin().addEngineer(out);
        else context_.admin().updateEngineer(id, out);
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void StaffPage::removeEngineer() {
    const int id = selectedId(engineers_);
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранного звукорежиссёра?"))) return;
    run([this, &id]() { context_.admin().removeEngineer(id); });
}

void StaffPage::editProducer(bool createNew) {
    const int id = createNew ? 0 : selectedId(producers_);
    if (!createNew && id == 0) return ui::info(this, Format::ru("Продюсеры"), Format::ru("Выберите продюсера в таблице."));
    QString n;
    QString ph;
    QString em;
    QString genre;
    double rate = 20.0;
    if (!createNew) {
        const Producer& p = context_.studio().queries().producers().get(id);
        n = Format::qs(p.getName());
        ph = Format::qs(p.getPhone());
        em = Format::qs(p.getEmail());
        genre = Format::qs(p.getGenreFocus());
        rate = p.getHourlyRate();
    }
    FormDialog dlg(createNew ? Format::ru("Новый продюсер") : Format::ru("Продюсер"), this);
    const auto* name = dlg.addText(Format::ru("Имя"), n);
    const auto* phone = dlg.addText(Format::ru("Телефон"), ph, QStringLiteral("+375291234567"));
    const auto* email = dlg.addText(Format::ru("Почта"), em);
    const auto* g = dlg.addText(Format::ru("Жанр"), genre);
    const auto* r = dlg.addNumber(Format::ru("Ставка в час"), 0.0, kMaxPay, rate, 2, QStringLiteral(" BYN"));
    dlg.setApplier([this, &createNew, &name, &phone, &email, &g, &r, &id]() {
        if (createNew) context_.admin().addProducer(Format::std8(name->text()), Format::std8(phone->text()), Format::std8(email->text()), Format::std8(g->text()), r->value());
        else context_.admin().updateProducer(id, Format::std8(name->text()), Format::std8(phone->text()), Format::std8(email->text()), Format::std8(g->text()), r->value());
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void StaffPage::removeProducer() {
    const int id = selectedId(producers_);
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранного продюсера?"))) return;
    run([this, &id]() { context_.admin().removeProducer(id); });
}
