#include "MetricCard.h"

#include <memory>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "Icons.h"
#include "ThemeManager.h"

MetricCard::MetricCard(const QString& iconName,
    const QString& caption,
    const QString& value,
    ThemeManager& themeManager,
    const QString& accentToken,
    QWidget* parent)
    : QFrame(parent),
    iconName_(iconName),
    accentToken_(accentToken),
    themeManager_(themeManager) {
    setObjectName(QStringLiteral("MetricCard"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* rowLayout = new QHBoxLayout(this);
    rowLayout->setContentsMargins(16, 16, 16, 16);
    rowLayout->setSpacing(12);

    iconLabel_ = new QLabel(this);
    iconLabel_->setFixedSize(44, 44);
    iconLabel_->setAlignment(Qt::AlignCenter);
    rowLayout->addWidget(iconLabel_, 0, Qt::AlignVCenter);

    auto textColOwner = std::make_unique<QVBoxLayout>();
    auto* textCol = textColOwner.get();
    textCol->setContentsMargins(0, 0, 0, 0);
    textCol->setSpacing(4);

    valueLabel_ = new QLabel(value, this);
    valueLabel_->setProperty("role", QStringLiteral("h1"));
    textCol->addWidget(valueLabel_);

    captionLabel_ = new QLabel(caption, this);
    captionLabel_->setProperty("role", QStringLiteral("caption"));
    captionLabel_->setWordWrap(true);
    textCol->addWidget(captionLabel_);

    rowLayout->addLayout(textColOwner.release(), 1);

    connect(&themeManager_, &ThemeManager::themeChanged, this, &MetricCard::applyTheme);
    applyTheme();
}

void MetricCard::setValue(const QString& value) {
    valueLabel_->setText(value);
}

void MetricCard::applyTheme() {
    const QColor accentColor = themeManager_.color(accentToken_);
    const QColor badgeBg = themeManager_.color(QStringLiteral("surface2"));
    const QColor borderColor = themeManager_.color(QStringLiteral("border"));

    iconLabel_->setStyleSheet(QStringLiteral(
        "QLabel { background-color: %1; border: 1px solid %2; border-radius: 22px; }")
        .arg(badgeBg.name(QColor::HexRgb), borderColor.name(QColor::HexRgb)));

    const QIcon icon = Icons::get(iconName_, accentColor, 20);
    const QPixmap pm = icon.pixmap(20, 20);
    iconLabel_->setPixmap(pm);
}