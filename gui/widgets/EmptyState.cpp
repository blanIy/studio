#include "EmptyState.h"

#include <QLabel>
#include <QPixmap>
#include <QSizePolicy>
#include <QVBoxLayout>

#include "Icons.h"
#include "ThemeManager.h"

EmptyState::EmptyState(const QString& iconName,
    const QString& title,
    const QString& text,
    ThemeManager& themeManager,
    QWidget* parent)
    : QWidget(parent),
    iconName_(iconName),
    themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(8);
    layout->addStretch(1);

    iconLabel_ = new QLabel(this);
    iconLabel_->setFixedSize(48, 48);
    iconLabel_->setAlignment(Qt::AlignCenter);
    layout->addWidget(iconLabel_, 0, Qt::AlignHCenter);

    titleLabel_ = new QLabel(title, this);
    titleLabel_->setProperty("role", QStringLiteral("h2"));
    titleLabel_->setAlignment(Qt::AlignHCenter);
    titleLabel_->setWordWrap(true);
    layout->addWidget(titleLabel_);

    textLabel_ = new QLabel(text, this);
    textLabel_->setProperty("role", QStringLiteral("caption"));
    textLabel_->setAlignment(Qt::AlignHCenter);
    textLabel_->setWordWrap(true);
    layout->addWidget(textLabel_);

    layout->addStretch(1);

    connect(&themeManager_, &ThemeManager::themeChanged, this, &EmptyState::applyTheme);
    applyTheme();
}

void EmptyState::setTitle(const QString& title) {
    titleLabel_->setText(title);
}

void EmptyState::setText(const QString& text) {
    textLabel_->setText(text);
}

void EmptyState::applyTheme() {
    const QColor mutedColor = themeManager_.color(QStringLiteral("muted"));
    const QColor surface2Color = themeManager_.color(QStringLiteral("surface2"));
    const QColor borderColor = themeManager_.color(QStringLiteral("border"));

    iconLabel_->setStyleSheet(QStringLiteral(
        "QLabel { background-color: %1; border: 1px solid %2; border-radius: 24px; }")
        .arg(surface2Color.name(QColor::HexRgb), borderColor.name(QColor::HexRgb)));

    const QIcon icon = Icons::get(iconName_, mutedColor, 22);
    iconLabel_->setPixmap(icon.pixmap(22, 22));
}