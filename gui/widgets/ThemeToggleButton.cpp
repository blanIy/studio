#include "ThemeToggleButton.h"

#include "Icons.h"
#include "ThemeManager.h"

ThemeToggleButton::ThemeToggleButton(ThemeManager& themeManager, QWidget* parent)
    : QToolButton(parent), themeManager_(themeManager) {
    setFixedSize(36, 36);
    setCursor(Qt::PointingHandCursor);

    connect(this, &QToolButton::clicked, &themeManager_, &ThemeManager::toggle);
    connect(&themeManager_, &ThemeManager::themeChanged, this, &ThemeToggleButton::syncWithTheme);

    syncWithTheme();
}

void ThemeToggleButton::syncWithTheme() {
    const bool isDark = themeManager_.mode() == ThemeMode::Dark;
    const QString iconName = isDark ? QStringLiteral("sun") : QStringLiteral("moon");
    const QString tooltip = isDark ? QString::fromUtf8("Светлая тема") : QString::fromUtf8("Тёмная тема");

    setToolTip(tooltip);
    setIcon(Icons::get(iconName, themeManager_.color(QStringLiteral("text")), 18));
    setIconSize(QSize(18, 18));
}