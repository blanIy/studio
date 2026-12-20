#include "NotificationBell.h"

#include "Format.h"
#include "Icons.h"
#include "ThemeManager.h"
#include "UiKit.h"

NotificationBell::NotificationBell(ThemeManager& themeManager, QWidget* parent) : QToolButton(parent), themeManager_(themeManager) {
    setObjectName(QStringLiteral("BellButton"));
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setToolTip(Format::ru("Уведомления"));
    setCursor(Qt::PointingHandCursor);
    setIconSize(QSize(20, 20));
    applyIcon();
    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) { applyIcon(); });
}

void NotificationBell::applyIcon() {
    setIcon(Icons::get(QStringLiteral("bell"), themeManager_.color(unread_ ? QStringLiteral("accent") : QStringLiteral("text")), 20));
}

void NotificationBell::setUnread(std::size_t count) {
    unread_ = count > 0;
    setText(unread_ ? QString::number(count) : QString());
    ui::setProp(this, "unread", unread_);
    applyIcon();
}
