#pragma once
#include <QFrame>
#include <QString>

class QLabel;
class ThemeManager;

class MetricCard : public QFrame {
    Q_OBJECT
public:
    MetricCard(const QString& iconName,
        const QString& caption,
        const QString& value,
        ThemeManager& themeManager,
        const QString& accentToken = QStringLiteral("accent"),
        QWidget* parent = nullptr);

    void setValue(const QString& value);

private slots:
    void applyTheme();

private:
    QString iconName_;
    QString accentToken_;
    ThemeManager& themeManager_;
    QLabel* iconLabel_ = nullptr;
    QLabel* valueLabel_ = nullptr;
    QLabel* captionLabel_ = nullptr;
};