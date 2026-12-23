#include "TeamPage.h"

#include <memory>
#include <QColor>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QResizeEvent>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStringList>
#include <QVBoxLayout>

#include "AppContext.h"
#include "UiKit.h"
#include "EmptyState.h"
#include "PageHeader.h"
#include "Person.h"
#include "Studio.h"
#include "ThemeManager.h"

TeamPage::TeamPage(AppContext& context,
    ThemeManager& themeManager,
    QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    const auto page = ui::scrollPageWithHeader(this, QString::fromUtf8("Команда"),
                                               QString::fromUtf8("Звукорежиссёры студии"));
    auto* container = page.container;
    auto* mainLayout = page.layout;

    auto gridOwner = std::make_unique<QGridLayout>();
    grid_ = gridOwner.get();
    grid_->setSpacing(12);
    mainLayout->addLayout(gridOwner.release());

    emptyState_ = new EmptyState(
        QStringLiteral("mic"),
        QString::fromUtf8("Информация появится позже"),
        QString::fromUtf8("Список звукорежиссёров пока пуст."),
        themeManager_,
        container);
    mainLayout->addWidget(emptyState_, 1);

    mainLayout->addStretch(1);

    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) {
        TeamPage::refresh();
        });

    TeamPage::refresh();
}

void TeamPage::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayoutCards();
}

QString TeamPage::initialsFromName(const QString& name) {
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("E");
    }
    if (const QStringList parts = trimmed.split(QLatin1Char(' '), Qt::SkipEmptyParts); parts.size() >= 2) {
        return parts.at(0).left(1).toUpper() + parts.at(1).left(1).toUpper();
    }
    return trimmed.left(2).toUpper();
}

QPixmap TeamPage::makeAvatar(const QString& name) const {
    const qreal dpr = devicePixelRatioF();
    constexpr int logicalSize = 44;
    const int pxSize = qMax(1, qRound(logicalSize * dpr));

    QPixmap pm(pxSize, pxSize);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);

    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setBrush(themeManager_.color(QStringLiteral("accent")));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(QRectF(0.5, 0.5, logicalSize - 1.0, logicalSize - 1.0));

    QFont f = font();
    f.setBold(true);
    f.setPointSize(11);
    painter.setFont(f);
    painter.setPen(themeManager_.color(QStringLiteral("on_accent")));
    painter.drawText(QRectF(0.0, 0.0, logicalSize, logicalSize), Qt::AlignCenter, initialsFromName(name));
    painter.end();

    return pm;
}

void TeamPage::clearCards() {
    ui::clearCards(grid_, cards_);
}

void TeamPage::relayoutCards() {
    if (cards_.empty()) return;
    int columns = 1;
    if (width() >= 900) columns = 3;
    else if (width() >= 560) columns = 2;
    ui::arrangeCards(grid_, cards_, columns);
}

void TeamPage::refresh() {
    clearCards();

    const auto& engineersRepo = context_.studio().queries().engineers();
    if (engineersRepo.empty()) {
        emptyState_->show();
        return;
    }

    emptyState_->hide();
    QWidget* parentBox = grid_->parentWidget();

    for (const SoundEngineer& eng : engineersRepo) {
        auto* card = new QFrame(parentBox);
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(16, 16, 16, 16);
        row->setSpacing(12);

        const QString engName = QString::fromStdString(eng.getName());
        auto* avatarLbl = new QLabel(card);
        avatarLbl->setFixedSize(44, 44);
        avatarLbl->setPixmap(makeAvatar(engName));
        row->addWidget(avatarLbl, 0, Qt::AlignVCenter);

        auto infoColOwner = std::make_unique<QVBoxLayout>();
        auto* infoCol = infoColOwner.get();
        infoCol->setContentsMargins(0, 0, 0, 0);
        infoCol->setSpacing(4);

        auto* nameLbl = new QLabel(engName, card);
        nameLbl->setProperty("role", QStringLiteral("h2"));
        nameLbl->setWordWrap(true);
        infoCol->addWidget(nameLbl);

        auto* specLbl = new QLabel(QString::fromStdString(eng.skillsLabel()), card);
        specLbl->setProperty("role", QStringLiteral("caption"));
        specLbl->setWordWrap(true);
        infoCol->addWidget(specLbl);

        auto* expLbl = new QLabel(
            QString::fromUtf8("Стаж: %1 лет").arg(eng.getExperienceYears()),
            card);
        expLbl->setProperty("role", QStringLiteral("caption"));
        infoCol->addWidget(expLbl);

        row->addLayout(infoColOwner.release(), 1);
        cards_.push_back(card);
    }

    relayoutCards();
}