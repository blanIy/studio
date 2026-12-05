#pragma once
#include <QToolButton>

class ThemeManager;

class ThemeToggleButton : public QToolButton {
    Q_OBJECT
public:
    explicit ThemeToggleButton(ThemeManager& themeManager, QWidget* parent = nullptr);

private slots:
    void syncWithTheme();

private:
    ThemeManager& themeManager_;
};