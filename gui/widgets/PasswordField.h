#pragma once
#include <QLineEdit>

class QAction;
class ThemeManager;

class PasswordField : public QLineEdit {
    Q_OBJECT
public:
    explicit PasswordField(ThemeManager& themeManager, QWidget* parent = nullptr);

private slots:
    void onActionToggled(bool checked);
    void syncIcon();

private:
    ThemeManager& themeManager_;
    QAction* toggleAction_ = nullptr;
};