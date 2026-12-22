#include "ContactsPage.h"

#include <memory>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QString>
#include <QVBoxLayout>

#include "Branding.h"
#include "Icons.h"
#include "PageHeader.h"
#include "ThemeManager.h"

namespace {

    QString sv(std::string_view v) {
        return QString::fromUtf8(v.data(), static_cast<int>(v.size()));
    }

}

ContactsPage::ContactsPage(ThemeManager& themeManager, QWidget* parent)
    : QWidget(parent), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(this);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(16);

    auto* header = new PageHeader(
        QString::fromUtf8("Контакты"),
        sv(branding::kStudioName),
        nullptr,
        container);
    mainLayout->addWidget(header);

    auto gridOwner = std::make_unique<QGridLayout>();
    grid_ = gridOwner.get();
    grid_->setSpacing(12);
    mainLayout->addLayout(gridOwner.release());

    struct ItemSpec {
        QString icon;
        QString label;
        QString value;
    };

    const std::vector<ItemSpec> specs = {
        {QStringLiteral("map-pin"), QString::fromUtf8("Адрес"), sv(branding::kAddress)},
        {QStringLiteral("phone"), QString::fromUtf8("Телефон"), sv(branding::kPhone)},
        {QStringLiteral("mail"), QString::fromUtf8("Электронная почта"), sv(branding::kEmail)},
        {QStringLiteral("clock"), QString::fromUtf8("Режим работы"), sv(branding::kWorkingHoursText)}
    };

    for (const auto& sp : specs) {
        auto* card = new QFrame(container);
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(16, 16, 16, 16);
        row->setSpacing(12);

        auto* iconLbl = new QLabel(card);
        iconLbl->setFixedSize(36, 36);
        iconLbl->setAlignment(Qt::AlignCenter);
        row->addWidget(iconLbl, 0, Qt::AlignVCenter);

        auto textColOwner = std::make_unique<QVBoxLayout>();
        auto* textCol = textColOwner.get();
        textCol->setContentsMargins(0, 0, 0, 0);
        textCol->setSpacing(4);

        auto* capLbl = new QLabel(sp.label, card);
        capLbl->setProperty("role", QStringLiteral("caption"));
        capLbl->setWordWrap(true);
        textCol->addWidget(capLbl);

        auto* valLbl = new QLabel(sp.value, card);
        valLbl->setProperty("role", QStringLiteral("h2"));
        valLbl->setWordWrap(true);
        textCol->addWidget(valLbl);

        row->addLayout(textColOwner.release(), 1);

        cards_.push_back(card);
        iconLabels_.push_back(iconLbl);
        iconNames_.push_back(sp.icon);
    }

    mainLayout->addStretch(1);

    connect(&themeManager_, &ThemeManager::themeChanged, this, &ContactsPage::applyThemeIcons);

    applyThemeIcons();
    relayoutCards();
}

void ContactsPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutCards();
}

void ContactsPage::applyThemeIcons() {
    const QColor col = themeManager_.color(QStringLiteral("accent"));
    for (std::size_t i = 0; i < iconLabels_.size(); ++i) {
        iconLabels_[i]->setPixmap(Icons::get(iconNames_[i], col, 20).pixmap(20, 20));
    }
}

void ContactsPage::relayoutCards() {
    if (cards_.empty()) {
        return;
    }
    while (std::unique_ptr<QLayoutItem> item{grid_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }

    int cols = 1;
    if (width() >= 900) {
        cols = 3;
    }
    else if (width() >= 560) {
        cols = 2;
    }

    for (std::size_t i = 0; i < cards_.size(); ++i) {
        const auto idx = static_cast<int>(i);
        grid_->addWidget(cards_[i], idx / cols, idx % cols);
    }
}