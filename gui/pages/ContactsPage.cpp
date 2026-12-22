#include "ContactsPage.h"
#include "UiKit.h"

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

    const auto page = ui::scrollPage(this);
    auto* container = page.container;
    auto* mainLayout = page.layout;

    auto headerOwner = std::make_unique<PageHeader>(
        QString::fromUtf8("Контакты"),
        sv(branding::kStudioName),
        nullptr,
        container);
    mainLayout->addWidget(headerOwner.release());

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
        auto cardOwner = std::make_unique<QFrame>(container);
        auto* card = cardOwner.get();
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        auto rowOwner = std::make_unique<QHBoxLayout>(card);
        auto* row = rowOwner.get();
        row->setContentsMargins(16, 16, 16, 16);
        row->setSpacing(12);

        auto iconOwner = std::make_unique<QLabel>(card);
        auto* iconLbl = iconOwner.get();
        iconLbl->setFixedSize(36, 36);
        iconLbl->setAlignment(Qt::AlignCenter);
        row->addWidget(iconOwner.release(), 0, Qt::AlignVCenter);

        auto textColOwner = std::make_unique<QVBoxLayout>();
        auto* textCol = textColOwner.get();
        textCol->setContentsMargins(0, 0, 0, 0);
        textCol->setSpacing(4);

        auto capOwner = std::make_unique<QLabel>(sp.label, card);
        auto* capLbl = capOwner.get();
        capLbl->setProperty("role", QStringLiteral("caption"));
        capLbl->setWordWrap(true);
        textCol->addWidget(capOwner.release());

        auto valOwner = std::make_unique<QLabel>(sp.value, card);
        auto* valLbl = valOwner.get();
        valLbl->setProperty("role", QStringLiteral("h2"));
        valLbl->setWordWrap(true);
        textCol->addWidget(valOwner.release());

        row->addLayout(textColOwner.release(), 1);

        cards_.push_back(card);
        iconLabels_.push_back(iconLbl);
        iconNames_.push_back(sp.icon);
        rowOwner.release();
        cardOwner.release();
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
    if (cards_.empty()) return;
    int columns = 1;
    if (width() >= 900) columns = 3;
    else if (width() >= 560) columns = 2;
    ui::arrangeCards(grid_, cards_, columns);
}