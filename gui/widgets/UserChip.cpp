#include "UserChip.h"

#include <QAction>
#include <QColor>
#include <QFont>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QRectF>
#include <QStringList>

#include "Icons.h"
#include "ThemeManager.h"

UserChip::UserChip(const QString& displayName,
    const QString& roleText,
    ThemeManager& themeManager,
    QWidget* parent)
    : QToolButton(parent),
    displayName_(displayName),
    roleText_(roleText),
    themeManager_(themeManager) {
    setObjectName(QStringLiteral("UserChip"));
    setPopupMode(QToolButton::InstantPopup);
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setCursor(Qt::PointingHandCursor);

    menu_ = new QMenu(this);
    const auto* profileAct = menu_->addAction(QString::fromUtf8("Профиль"));
    const auto* aboutAct = menu_->addAction(QString::fromUtf8("О программе"));
    menu_->addSeparator();
    const auto* logoutAct = menu_->addAction(QString::fromUtf8("Выйти"));

    connect(profileAct, &QAction::triggered, this, &UserChip::profileRequested);
    connect(aboutAct, &QAction::triggered, this, &UserChip::aboutRequested);
    connect(logoutAct, &QAction::triggered, this, &UserChip::logoutRequested);

    setMenu(menu_);

    connect(&themeManager_, &ThemeManager::themeChanged, this, &UserChip::rebuildAppearance);
    rebuildAppearance();
}

void UserChip::setUserInfo(const QString& displayName, const QString& roleText) {
    displayName_ = displayName;
    roleText_ = roleText;
    rebuildAppearance();
}

QString UserChip::makeInitials(const QString& source) {
    const QString trimmed = source.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("U");
    }

    if (const QStringList parts = trimmed.split(QLatin1Char(' '), Qt::SkipEmptyParts); parts.size() >= 2) {
        const QString first = parts.at(0).left(1).toUpper();
        const QString second = parts.at(1).left(1).toUpper();
        return first + second;
    }
    return trimmed.left(2).toUpper();
}

QPixmap UserChip::renderAvatarPixmap() const {
    const qreal dpr = devicePixelRatioF();
    constexpr int logicalSize = 28;
    const int pxSize = qMax(1, qRound(logicalSize * dpr));

    QPixmap pm(pxSize, pxSize);
    pm.fill(Qt::transparent);
    pm.setDevicePixelRatio(dpr);

    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor bgCol = themeManager_.color(QStringLiteral("accent"));
    const QColor fgCol = themeManager_.color(QStringLiteral("on_accent"));

    painter.setBrush(bgCol);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(QRectF(0.5, 0.5, logicalSize - 1.0, logicalSize - 1.0));

    QFont f = font();
    f.setBold(true);
    f.setPointSize(9);
    painter.setFont(f);
    painter.setPen(fgCol);
    painter.drawText(QRectF(0.0, 0.0, logicalSize, logicalSize), Qt::AlignCenter, makeInitials(displayName_));
    painter.end();

    return pm;
}

void UserChip::rebuildAppearance() {
    const QColor textCol = themeManager_.color(QStringLiteral("text"));
    menu_->actions().at(0)->setIcon(Icons::get(QStringLiteral("user"), textCol, 16));
    menu_->actions().at(1)->setIcon(Icons::get(QStringLiteral("info"), textCol, 16));
    menu_->actions().at(3)->setIcon(Icons::get(QStringLiteral("logout"), textCol, 16));

    setIcon(QIcon(renderAvatarPixmap()));
    setIconSize(QSize(28, 28));

    if (roleText_.isEmpty()) {
        setText(displayName_);
    }
    else {
        setText(QString::fromUtf8("%1 (%2)").arg(displayName_, roleText_));
    }
}