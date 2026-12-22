#include "PublicHomePage.h"

#include <memory>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QString>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Branding.h"
#include "ImagePanel.h"
#include "MetricCard.h"
#include "PageHeader.h"
#include "PortfolioSection.h"
#include "Studio.h"
#include "ThemeManager.h"

namespace {

    QString sv(std::string_view v) {
        return QString::fromUtf8(v.data(), static_cast<int>(v.size()));
    }

    QFrame* makeInfoCard(const QString& title, const QString& description, QWidget* parent) {
        auto* card = new QFrame(parent);
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        auto* layout = new QVBoxLayout(card);
        layout->setContentsMargins(16, 16, 16, 16);
        layout->setSpacing(6);

        auto* titleLbl = new QLabel(title, card);
        titleLbl->setProperty("role", QStringLiteral("h2"));
        titleLbl->setWordWrap(true);
        layout->addWidget(titleLbl);

        auto* descLbl = new QLabel(description, card);
        descLbl->setProperty("role", QStringLiteral("caption"));
        descLbl->setWordWrap(true);
        layout->addWidget(descLbl);

        return card;
    }

}

PublicHomePage::PublicHomePage(AppContext& context,
    ThemeManager& themeManager,
    QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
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
        QString::fromUtf8("О студии"),
        sv(branding::kAppSubtitle),
        nullptr,
        container);
    mainLayout->addWidget(header);

    heroBanner_ = new ImagePanel(QStringLiteral("dashboard_banner.jpg"), themeManager_, container);
    heroBanner_->setObjectName(QStringLiteral("HeroCard"));
    heroBanner_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);

    auto* heroLayout = new QVBoxLayout(heroBanner_);
    heroLayout->setContentsMargins(24, 24, 24, 24);
    heroLayout->setSpacing(10);

    auto* heroTitle = new QLabel(sv(branding::kStudioName), heroBanner_);
    heroTitle->setProperty("role", QStringLiteral("h1"));
    heroTitle->setWordWrap(true);
    heroLayout->addWidget(heroTitle);

    auto* heroTagline = new QLabel(sv(branding::kStudioTagline), heroBanner_);
    heroTagline->setProperty("role", QStringLiteral("h2"));
    heroTagline->setWordWrap(true);
    heroLayout->addWidget(heroTagline);

    auto heroActionsOwner = std::make_unique<QHBoxLayout>();
    auto* heroActions = heroActionsOwner.get();
    heroActions->setSpacing(12);

    loginBtn_ = new QPushButton(QString::fromUtf8("Войти"), heroBanner_);
    loginBtn_->setProperty("variant", QStringLiteral("primary"));
    heroActions->addWidget(loginBtn_);

    bookBtn_ = new QPushButton(QString::fromUtf8("Записаться"), heroBanner_);
    bookBtn_->setProperty("variant", QStringLiteral("secondary"));
    heroActions->addWidget(bookBtn_);

    heroActions->addStretch(1);
    heroLayout->addLayout(heroActionsOwner.release());

    mainLayout->addWidget(heroBanner_);

    auto* aboutTitle = new QLabel(QString::fromUtf8("О нас"), container);
    aboutTitle->setProperty("role", QStringLiteral("h2"));
    mainLayout->addWidget(aboutTitle);

    auto* aboutCard = new QFrame(container);
    aboutCard->setObjectName(QStringLiteral("CardFrame"));
    aboutCard->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* aboutLayout = new QVBoxLayout(aboutCard);
    aboutLayout->setContentsMargins(20, 18, 20, 18);
    aboutLayout->setSpacing(8);

    auto* p1 = new QLabel(sv(branding::kAboutParagraph1), aboutCard);
    p1->setWordWrap(true);
    aboutLayout->addWidget(p1);

    auto* p2 = new QLabel(sv(branding::kAboutParagraph2), aboutCard);
    p2->setProperty("role", QStringLiteral("caption"));
    p2->setWordWrap(true);
    aboutLayout->addWidget(p2);

    auto* p3 = new QLabel(sv(branding::kAboutParagraph3), aboutCard);
    p3->setProperty("role", QStringLiteral("caption"));
    p3->setWordWrap(true);
    aboutLayout->addWidget(p3);

    mainLayout->addWidget(aboutCard);

    auto* servicesTitle = new QLabel(QString::fromUtf8("Услуги"), container);
    servicesTitle->setProperty("role", QStringLiteral("h2"));
    mainLayout->addWidget(servicesTitle);

    auto servicesGridOwner = std::make_unique<QGridLayout>();
    servicesGrid_ = servicesGridOwner.get();
    servicesGrid_->setSpacing(12);
    mainLayout->addLayout(servicesGridOwner.release());

    serviceCards_.push_back(makeInfoCard(sv(branding::kServiceRecordingTitle), sv(branding::kServiceRecordingDesc), container));
    serviceCards_.push_back(makeInfoCard(sv(branding::kServiceMixingTitle), sv(branding::kServiceMixingDesc), container));
    serviceCards_.push_back(makeInfoCard(sv(branding::kServiceMasteringTitle), sv(branding::kServiceMasteringDesc), container));
    serviceCards_.push_back(makeInfoCard(sv(branding::kServiceRehearsalTitle), sv(branding::kServiceRehearsalDesc), container));

    auto* stepsTitle = new QLabel(QString::fromUtf8("Как это работает"), container);
    stepsTitle->setProperty("role", QStringLiteral("h2"));
    mainLayout->addWidget(stepsTitle);

    auto stepsGridOwner = std::make_unique<QGridLayout>();
    stepsGrid_ = stepsGridOwner.get();
    stepsGrid_->setSpacing(12);
    mainLayout->addLayout(stepsGridOwner.release());

    stepCards_.push_back(makeInfoCard(sv(branding::kStep1Title), sv(branding::kStep1Desc), container));
    stepCards_.push_back(makeInfoCard(sv(branding::kStep2Title), sv(branding::kStep2Desc), container));
    stepCards_.push_back(makeInfoCard(sv(branding::kStep3Title), sv(branding::kStep3Desc), container));

    mainLayout->addWidget(new PortfolioSection(container));

    auto* statsTitle = new QLabel(QString::fromUtf8("Студия в цифрах"), container);
    statsTitle->setProperty("role", QStringLiteral("h2"));
    mainLayout->addWidget(statsTitle);

    auto statsGridOwner = std::make_unique<QGridLayout>();
    statsGrid_ = statsGridOwner.get();
    statsGrid_->setSpacing(12);
    mainLayout->addLayout(statsGridOwner.release());

    mainLayout->addStretch(1);

    connect(loginBtn_, &QPushButton::clicked, this, [this]() {
        emit loginRequested(Role::CLIENT);
        });
    connect(bookBtn_, &QPushButton::clicked, this, [this]() {
        emit navigateRequested(QStringLiteral("catalog"));
        });

    PublicHomePage::refresh();
}

void PublicHomePage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutCards(servicesGrid_, serviceCards_);
    relayoutCards(stepsGrid_, stepCards_);
    relayoutCards(statsGrid_, metricCards_);
}

void PublicHomePage::clearMetricCards() {
    while (std::unique_ptr<QLayoutItem> item{statsGrid_->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }
    for (QWidget* w : metricCards_) {
        w->hide();
        w->deleteLater();
    }
    metricCards_.clear();
}

void PublicHomePage::relayoutCards(QGridLayout* grid, const std::vector<QWidget*>& items) const {
    if (!grid || items.empty()) {
        return;
    }
    while (std::unique_ptr<QLayoutItem> item{grid->takeAt(0)}) {
        // Destruction of the detached layout item is the work of this iteration.
    }

    int cols = 1;
    if (width() >= 900) {
        cols = 3;
    }
    else if (width() >= 560) {
        cols = 2;
    }

    for (std::size_t i = 0; i < items.size(); ++i) {
        const auto idx = static_cast<int>(i);
        grid->addWidget(items[i], idx / cols, idx % cols);
    }
}

void PublicHomePage::refresh() {
    clearMetricCards();

    const Studio& st = context_.studio();
    const QString hoursStr = QString::fromUtf8("%1:00–%2:00")
        .arg(Studio::kOpenHour, 2, 10, QLatin1Char('0'))
        .arg(Studio::kCloseHour, 2, 10, QLatin1Char('0'));

    metricCards_.push_back(new MetricCard(
        QStringLiteral("sliders"),
        QString::fromUtf8("Залы"),
        QString::number(st.rooms().size()),
        themeManager_,
        QStringLiteral("accent"),
        this));
    metricCards_.push_back(new MetricCard(
        QStringLiteral("mic"),
        QString::fromUtf8("Звукорежиссёры"),
        QString::number(st.engineers().size()),
        themeManager_,
        QStringLiteral("accent"),
        this));
    metricCards_.push_back(new MetricCard(
        QStringLiteral("clock"),
        QString::fromUtf8("Время работы"),
        hoursStr,
        themeManager_,
        QStringLiteral("accent"),
        this));

    relayoutCards(servicesGrid_, serviceCards_);
    relayoutCards(stepsGrid_, stepCards_);
    relayoutCards(statsGrid_, metricCards_);
}