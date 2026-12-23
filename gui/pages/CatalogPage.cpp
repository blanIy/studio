#include "CatalogPage.h"

#include <memory>
#include <algorithm>

#include <QGridLayout>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "ImagePanel.h"
#include "PageHeader.h"
#include "ServiceWizardDialog.h"
#include "UiKit.h"

namespace {

constexpr int kTwoColumnsFrom = 1000;
constexpr int kCardImageMaxHeight = 190;

}  // namespace

CatalogPage::CatalogPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Каталог услуг"),
                                   Format::ru("Выберите услугу, укажите параметры и добавьте её в «Мои покупки»"), nullptr, this));

    container_ = new QWidget(this);
    grid_ = new QGridLayout(container_);
    grid_->setContentsMargins(0, 0, 8, 0);
    grid_->setSpacing(16);
    scroll_ = ui::scroll(container_, this);
    root->addWidget(scroll_, 1);
    CatalogPage::refresh();
}

std::vector<const Service*> CatalogPage::sellable() const {
    std::vector<const Service*> list;
    for (const auto& s : context_.studio().catalog().services())
        if (s->isSellable()) list.push_back(s.get());
    std::ranges::sort(list, [](const Service* a, const Service* b) { return a->getSortOrder() < b->getSortOrder(); });
    return list;
}

QWidget* CatalogPage::buildCard(const Service& s) {
    auto* card = ui::card(container_);
    auto* l = new QVBoxLayout(card);
    l->setContentsMargins(16, 16, 16, 16);
    l->setSpacing(8);

    auto* image = new ImagePanel(QStringLiteral("services/%1.jpg").arg(Format::qs(s.getImageKey())), themeManager_, card);
    image->setAspectRatio(16.0 / 9.0);
    image->setMaximumHeight(kCardImageMaxHeight);
    l->addWidget(image);
    l->addWidget(ui::label(Format::qs(s.getName()), "h2", card));
    l->addWidget(ui::label(Format::qs(s.getShortDescription()), "caption", card));

    QStringList lines;
    if (const auto* hourly = dynamic_cast<const HourlyService*>(&s)) {
        for (const StudioRoom& r : context_.studio().queries().rooms()) {
            const double rate = hourly->mode() == HourlyMode::RECORDING ? r.getRecordingRatePerHour() : r.getRentalRatePerHour();
            lines << Format::ru("%1 — %2 в час").arg(Format::qs(r.getName()), Format::money(rate));
        }
    }
    for (const Tariff& t : s.tariffs()) {
        const QString per = s.model() == ServiceModel::PER_TRACK ? Format::ru(" за трек") : QString();
        QString line = Format::ru("%1 — %2%3").arg(Format::qs(t.name), Format::money(t.price), per);
        if (!t.note.empty()) line += Format::ru(" (%1)").arg(Format::qs(t.note));
        lines << line;
    }
    if (!lines.isEmpty()) l->addWidget(ui::label(lines.join(QLatin1Char('\n')), nullptr, card));

    const bool slot = s.wizardTemplate() == WizardTemplate::SLOT;
    auto* order = ui::button(slot ? Format::ru("Записаться") : Format::ru("Заказать"), "primary", card);
    order->setCursor(Qt::PointingHandCursor);
    l->addStretch(1);
    l->addWidget(order);
    const int id = s.getId();
    connect(order, &QPushButton::clicked, this, [this, id]() { orderService(id); });
    cardById_[id] = card;
    return card;
}

void CatalogPage::refresh() {
    ui::clearLayout(grid_);
    cards_.clear();
    cardById_.clear();
    columns_ = 0;
    for (const Service* s : sellable()) cards_.push_back(buildCard(*s));
    if (cards_.empty()) {
        grid_->addWidget(ui::label(Format::ru("Каталог пока пуст."), "caption", container_), 0, 0);
        return;
    }
    reflow();
}

void CatalogPage::reflow() {
    const int cols = width() >= kTwoColumnsFrom ? 2 : 1;
    if (cols == columns_ && grid_->count() == static_cast<int>(cards_.size())) return;
    columns_ = cols;
    while (std::unique_ptr<QLayoutItem> item{grid_->takeAt(0)}) {
        // Detached items are destroyed; their widgets are retained for reflow.
    }
    for (int i = 0; i < static_cast<int>(cards_.size()); ++i) grid_->addWidget(cards_[static_cast<std::size_t>(i)], i / cols, i % cols, Qt::AlignTop);
    for (int c = 0; c < cols; ++c) grid_->setColumnStretch(c, 1);
}

void CatalogPage::resizeEvent(QResizeEvent* event) {
    PageBase::resizeEvent(event);
    if (!cards_.empty()) reflow();
}

void CatalogPage::scrollToService(int serviceId) {
    QTimer::singleShot(0, this, [this, serviceId]() {
        const auto it = cardById_.find(serviceId);
        if (it == cardById_.end()) return;
        auto* anim = new QPropertyAnimation(scroll_->verticalScrollBar(), "value", this);
        anim->setDuration(300);
        anim->setEndValue(it->second->y());
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

void CatalogPage::orderService(int serviceId) {
    if (!context_.loggedIn()) {
        emit guestOrderRequested(serviceId);
        return;
    }
    if (context_.currentRole() != Role::CLIENT) {
        ui::info(this, Format::ru("Заказ услуги"), Format::ru("Заказывать услуги могут только клиенты."));
        return;
    }
    ServiceWizardDialog dlg(context_, themeManager_, serviceId, this);
    if (dlg.exec() == QDialog::Accepted) {
        emit dataChanged();
        emit navigateRequested(QStringLiteral("purchases"));
    }
}
