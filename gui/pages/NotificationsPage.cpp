#include "NotificationsPage.h"

#include <memory>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

namespace {
constexpr std::size_t kMaxShown = 100;
}

NotificationsPage::NotificationsPage(AppContext& context, QWidget* parent) : PageBase(parent), context_(context) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);

    auto* readAll = ui::button(Format::ru("Прочитать все"), "secondary", this);
    root->addWidget(new PageHeader(Format::ru("Уведомления"), Format::ru("Напоминания, статусы заказов и предложения студии"), readAll, this));
    connect(readAll, &QPushButton::clicked, this, [this]() {
        if (ui::guarded(this, [this]() { context_.notifications().markAllRead(); })) emit dataChanged();
    });

    auto* content = new QWidget(this);
    list_ = new QVBoxLayout(content);
    list_->setContentsMargins(0, 0, 8, 0);
    list_->setSpacing(10);
    root->addWidget(ui::scroll(content, this), 1);
}

void NotificationsPage::refresh() {
    ui::clearLayout(list_);
    if (!context_.loggedIn()) return;
    const auto notes = context_.notifications().mine();
    if (notes.empty()) list_->addWidget(ui::label(Format::ru("Уведомлений пока нет."), "caption"));

    std::vector<const RescheduleOffer*> offers;
    if (context_.currentRole() == Role::CLIENT) offers = context_.failures().myOffers();

    std::size_t shown = 0;
    for (const Notification* n : notes) {
        if (++shown > kMaxShown) break;
        const NotificationData& d = n->data();
        auto* card = ui::card();
        ui::setProp(card, "unread", !d.read);
        auto* l = new QVBoxLayout(card);
        l->setContentsMargins(16, 12, 16, 12);
        l->setSpacing(6);
        auto headOwner = std::make_unique<QHBoxLayout>();
        auto* head = headOwner.get();
        head->addWidget(ui::label(Format::qs(d.title), "h2", card), 1);
        head->addWidget(ui::label(Format::dateTime(d.createdAt), "caption", card));
        l->addLayout(headOwner.release());
        l->addWidget(ui::label(Format::qs(d.text), nullptr, card));

        auto actionsOwner = std::make_unique<QHBoxLayout>();
        auto* actions = actionsOwner.get();
        addMatchingOffers(actions, card, d.offerId, offers);
        actions->addStretch(1);
        if (!d.read) {
            auto* mark = ui::button(Format::ru("Прочитано"), "ghost", card);
            const int id = d.id;
            connect(mark, &QPushButton::clicked, this, [this, id]() {
                if (ui::guarded(this, [this, &id]() { context_.notifications().markRead(id); })) emit dataChanged();
            });
            actions->addWidget(mark);
        }
        l->addLayout(actionsOwner.release());
        list_->addWidget(card);
    }
    list_->addStretch(1);
}

void NotificationsPage::addMatchingOffers(QHBoxLayout* actions, QWidget* card, int offerId,
                                          const std::vector<const RescheduleOffer*>& offers) {
    if (offerId == 0) return;
    for (const RescheduleOffer* offer : offers) {
        if (offer->getId() != offerId || !offer->isOpen()) continue;
        addOfferActions(actions, card, *offer);
    }
}

void NotificationsPage::addOfferActions(QHBoxLayout* actions, QWidget* card, const RescheduleOffer& offer) {
    int index = 0;
    for (const OfferOption& opt : offer.data().options) {
        auto* b = ui::button(Format::ru("%1, %2").arg(Format::dateTime(opt.start), Format::roomName(context_.studio(), opt.roomId)), "primary", card);
        const int offerId = offer.getId();
        const int idx = index++;
        connect(b, &QPushButton::clicked, this, [this, offerId, idx]() {
            if (ui::guarded(this, [this, &offerId, &idx]() { context_.failures().acceptOffer(offerId, idx, context_.now()); })) emit dataChanged();
        });
        actions->addWidget(b);
    }
    auto* refund = ui::button(Format::ru("Вернуть деньги"), "danger", card);
    const int offerId = offer.getId();
    connect(refund, &QPushButton::clicked, this, [this, offerId]() {
        if (!ui::confirm(this, Format::ru("Возврат"), Format::ru("Сеанс будет отменён, деньги вернутся на карту. Продолжить?"))) return;
        if (ui::guarded(this, [this, &offerId]() { context_.failures().declineOffer(offerId, context_.now()); })) emit dataChanged();
    });
    actions->addWidget(refund);
}

