#pragma once
#include <QString>
#include <QWidget>

class QLabel;
class ThemeManager;

class EmptyState : public QWidget {
    Q_OBJECT
public:
    EmptyState(const QString& iconName,
        const QString& title,
        const QString& text,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void setTitle(const QString& title);
    void setText(const QString& text);

private slots:
    void applyTheme();

private:
    QString iconName_;
    ThemeManager& themeManager_;
    QLabel* iconLabel_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QLabel* textLabel_ = nullptr;
};