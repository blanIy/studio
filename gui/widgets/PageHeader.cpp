#include "PageHeader.h"

#include <memory>
#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QVBoxLayout>

PageHeader::PageHeader(const QString& title,
    const QString& subtitle,
    QWidget* actions,
    QWidget* parent)
    : QWidget(parent) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* rootLayout = new QHBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(16);

    auto textLayoutOwner = std::make_unique<QVBoxLayout>();
    auto* textLayout = textLayoutOwner.get();
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(4);

    titleLabel_ = new QLabel(title, this);
    titleLabel_->setProperty("role", QStringLiteral("h1"));
    titleLabel_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    textLayout->addWidget(titleLabel_);

    subtitleLabel_ = new QLabel(subtitle, this);
    subtitleLabel_->setProperty("role", QStringLiteral("caption"));
    subtitleLabel_->setWordWrap(true);
    subtitleLabel_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    subtitleLabel_->setVisible(!subtitle.isEmpty());
    textLayout->addWidget(subtitleLabel_);

    rootLayout->addLayout(textLayoutOwner.release(), 1);

    if (actions) {
        actions->setParent(this);
        actions->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Preferred);
        rootLayout->addWidget(actions, 0, Qt::AlignVCenter);
    }
}

void PageHeader::setTitle(const QString& title) {
    titleLabel_->setText(title);
}

void PageHeader::setSubtitle(const QString& subtitle) {
    subtitleLabel_->setText(subtitle);
    subtitleLabel_->setVisible(!subtitle.isEmpty());
}