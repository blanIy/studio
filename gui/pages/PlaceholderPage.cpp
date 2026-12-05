#include "PlaceholderPage.h"

#include <QFrame>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "EmptyState.h"
#include "ThemeManager.h"

PlaceholderPage::PlaceholderPage(const QString& sectionTitle,
    int targetStage,
    ThemeManager& themeManager,
    QWidget* parent)
    : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->setSpacing(0);

    auto* card = new QFrame(this);
    card->setObjectName(QStringLiteral("CardFrame"));
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(card);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(24, 24, 24, 24);
    cardLayout->setSpacing(0);

    auto* empty = new EmptyState(
        QStringLiteral("clock"),
        QString::fromUtf8("%1 в разработке").arg(sectionTitle),
        QString::fromUtf8("Раздел появится на этапе %1").arg(targetStage),
        themeManager,
        card);
    cardLayout->addWidget(empty);
}