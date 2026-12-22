#pragma once
#include <QToolButton>

class ThemeManager;

// Колокольчик в шапке: число непрочитанных рядом с иконкой, при наличии непрочитанных кнопка подсвечена.
class NotificationBell : public QToolButton {
    Q_OBJECT
public:
    explicit NotificationBell(ThemeManager& themeManager, QWidget* parent = nullptr);
    void setUnread(std::size_t count);

private:
    void applyIcon();

    ThemeManager& themeManager_;
    bool unread_ = false;
};
