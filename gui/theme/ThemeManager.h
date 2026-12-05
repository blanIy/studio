#pragma once
#include <QColor>
#include <QHash>
#include <QObject>
#include <QString>

class QApplication;

enum class ThemeMode { Dark, Light };

class ThemeManager : public QObject {
    Q_OBJECT
public:
    explicit ThemeManager(QApplication& app, QObject* parent = nullptr);

    ThemeMode mode() const noexcept { return mode_; }
    QColor color(const QString& token) const;
    void setMode(ThemeMode m);
    void toggle();

signals:
    void themeChanged(ThemeMode mode);

private:
    QHash<QString, QColor> tokensFor(ThemeMode m) const;
    void applyCurrent();
    void savePreference() const;
    static ThemeMode loadPreference();

    QApplication& app_;
    ThemeMode mode_ = ThemeMode::Dark;
    QHash<QString, QColor> currentTokens_;
};