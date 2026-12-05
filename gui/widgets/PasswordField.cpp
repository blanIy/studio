#include "PasswordField.h"

#include <QAction>
#include <QSize>

#include "Icons.h"
#include "ThemeManager.h"

PasswordField::PasswordField(ThemeManager& themeManager, QWidget* parent)
    : QLineEdit(parent), themeManager_(themeManager) {
    setEchoMode(QLineEdit::Password);

    toggleAction_ = addAction(QIcon(), QLineEdit::TrailingPosition);
    toggleAction_->setCheckable(true);

    connect(toggleAction_, &QAction::toggled, this, &PasswordField::onActionToggled);
    connect(&themeManager_, &ThemeManager::themeChanged, this, &PasswordField::syncIcon);

    syncIcon();
}

void PasswordField::onActionToggled(bool checked) {
    setEchoMode(checked ? QLineEdit::Normal : QLineEdit::Password);
    syncIcon();
}

void PasswordField::syncIcon() {
    if (!toggleAction_) {
        return;
    }
    const bool revealed = toggleAction_->isChecked();
    const QString iconName = revealed ? QStringLiteral("eye-off") : QStringLiteral("eye");
    const QString tooltip = revealed
        ? QString::fromUtf8("Скрыть пароль")
        : QString::fromUtf8("Показать пароль");

    toggleAction_->setIcon(Icons::get(iconName, themeManager_.color(QStringLiteral("muted")), 18));
    toggleAction_->setToolTip(tooltip);
}