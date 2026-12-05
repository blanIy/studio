#include "PlaceholderPage.h"

#include <QFrame>
#include <QLabel>
#include <QSizePolicy>
#include <QVBoxLayout>

PlaceholderPage::PlaceholderPage(const QString& sectionTitle, int targetStage, QWidget* parent)
    : QWidget(parent) {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->addStretch(1);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
    rootLayout->addWidget(card);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 24, 24, 24);
    cardLayout->setSpacing(10);

    auto* titleLabel = new QLabel(sectionTitle, card);
    titleLabel->setObjectName(QStringLiteral("TitleLabel"));
    cardLayout->addWidget(titleLabel);

    auto* infoLabel = new QLabel(
        QString::fromUtf8("Раздел «%1» будет реализован на этапе %2.").arg(sectionTitle).arg(targetStage),
        card);
    infoLabel->setObjectName(QStringLiteral("SubtitleLabel"));
    infoLabel->setWordWrap(true);
    cardLayout->addWidget(infoLabel);

    rootLayout->addStretch(1);
}