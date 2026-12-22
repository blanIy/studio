#include "ThemeManager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QFont>
#include <QPalette>
#include <QRegularExpression>
#include <QSettings>
#include <QStringList>
#include <QStyleHints>

ThemeManager::ThemeManager(QApplication& app, QObject* parent)
    : QObject(parent), app_(app), mode_(loadPreference()) {
    applyCurrent();
}

QColor ThemeManager::color(const QString& token) const {
    if (const auto it = currentTokens_.constFind(token); it != currentTokens_.constEnd()) {
        return it.value();
    }
    qWarning("Unknown theme token requested: %s", qPrintable(token));
    return QColor();
}

void ThemeManager::setMode(ThemeMode m) {
    if (mode_ == m && !currentTokens_.isEmpty()) {
        return;
    }
    mode_ = m;
    applyCurrent();
    savePreference();
    emit themeChanged(mode_);
}

void ThemeManager::toggle() {
    using enum ThemeMode;
    setMode(mode_ == Dark ? Light : Dark);
}

QHash<QString, QColor> ThemeManager::tokensFor(ThemeMode m) const {
    const bool dark = m == ThemeMode::Dark;
    return {
        {QStringLiteral("bg"), QColor(dark ? QStringLiteral("#121318") : QStringLiteral("#f5f4f8"))},
        {QStringLiteral("surface"), QColor(dark ? QStringLiteral("#1a1c24") : QStringLiteral("#ffffff"))},
        {QStringLiteral("surface2"), QColor(dark ? QStringLiteral("#232631") : QStringLiteral("#eeecf4"))},
        {QStringLiteral("border"), QColor(dark ? QStringLiteral("#323646") : QStringLiteral("#dcd8e8"))},
        {QStringLiteral("text"), QColor(dark ? QStringLiteral("#ecebf2") : QStringLiteral("#1b1926"))},
        {QStringLiteral("muted"), QColor(dark ? QStringLiteral("#9b97ad") : QStringLiteral("#635e75"))},
        {QStringLiteral("accent"), QColor(dark ? QStringLiteral("#9b6dff") : QStringLiteral("#6d3df2"))},
        {QStringLiteral("accent_hover"), QColor(dark ? QStringLiteral("#b18cff") : QStringLiteral("#5828dc"))},
        {QStringLiteral("on_accent"), QColor(dark ? QStringLiteral("#ffffff") : QStringLiteral("#ffffff"))},
        {QStringLiteral("success"), QColor(dark ? QStringLiteral("#3ecf8e") : QStringLiteral("#1b8a5a"))},
        {QStringLiteral("warning"), QColor(dark ? QStringLiteral("#f5a524") : QStringLiteral("#b7791f"))},
        {QStringLiteral("danger"), QColor(dark ? QStringLiteral("#f0506e") : QStringLiteral("#c92a4a"))},
        {QStringLiteral("info"), QColor(dark ? QStringLiteral("#5aa9ff") : QStringLiteral("#1c6fd1"))},
        {QStringLiteral("hero_from"), QColor(dark ? QStringLiteral("#291c47") : QStringLiteral("#ebe3ff"))},
        {QStringLiteral("hero_to"), QColor(dark ? QStringLiteral("#121318") : QStringLiteral("#d8caff"))}
    };
}

void ThemeManager::applyCurrent() {
    currentTokens_ = tokensFor(mode_);

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (auto* hints = app_.styleHints()) {
        hints->setColorScheme(mode_ == ThemeMode::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    }
#endif
    QApplication::setStyle(QStringLiteral("Fusion"));

    QFont baseFont(QStringLiteral("Segoe UI"));
    baseFont.setFamilies({ QStringLiteral("Segoe UI"), QStringLiteral("Inter"), QStringLiteral("Noto Sans") });
    baseFont.setPointSize(10);
    QApplication::setFont(baseFont);

    QPalette pal;
    pal.setColor(QPalette::Window, color(QStringLiteral("bg")));
    pal.setColor(QPalette::WindowText, color(QStringLiteral("text")));
    pal.setColor(QPalette::Base, color(QStringLiteral("surface2")));
    pal.setColor(QPalette::AlternateBase, color(QStringLiteral("surface")));
    pal.setColor(QPalette::Text, color(QStringLiteral("text")));
    pal.setColor(QPalette::PlaceholderText, color(QStringLiteral("muted")));
    pal.setColor(QPalette::Button, color(QStringLiteral("surface")));
    pal.setColor(QPalette::ButtonText, color(QStringLiteral("text")));
    pal.setColor(QPalette::BrightText, color(QStringLiteral("on_accent")));
    pal.setColor(QPalette::Highlight, color(QStringLiteral("accent")));
    pal.setColor(QPalette::HighlightedText, color(QStringLiteral("on_accent")));
    pal.setColor(QPalette::ToolTipBase, color(QStringLiteral("surface")));
    pal.setColor(QPalette::ToolTipText, color(QStringLiteral("text")));
    pal.setColor(QPalette::Mid, color(QStringLiteral("border")));
    pal.setColor(QPalette::Dark, color(QStringLiteral("border")));
    pal.setColor(QPalette::Light, color(QStringLiteral("surface2")));
    pal.setColor(QPalette::Disabled, QPalette::Text, color(QStringLiteral("muted")));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, color(QStringLiteral("muted")));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, color(QStringLiteral("muted")));
    QApplication::setPalette(pal);

    QFile qssFile(QStringLiteral(":/theme.qss.in"));
    if (qssFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString qss = QString::fromUtf8(qssFile.readAll());
        for (auto it = currentTokens_.constBegin(); it != currentTokens_.constEnd(); ++it) {
            qss.replace(QStringLiteral("@") + it.key() + QStringLiteral("@"), it.value().name(QColor::HexRgb));
        }
#ifndef NDEBUG
        static const QRegularExpression unresolvedRe(QStringLiteral("@[a-z0-9_]+@"));
        auto matchIt = unresolvedRe.globalMatch(qss);
        QStringList unresolved;
        while (matchIt.hasNext()) {
            unresolved.append(matchIt.next().captured(0));
        }
        if (!unresolved.isEmpty()) {
            qWarning("Unresolved QSS tokens: %s", qPrintable(unresolved.join(QStringLiteral(", "))));
        }
#endif
        app_.setStyleSheet(qss);
    }
    else {
        qWarning("Failed to open :/theme.qss.in");
    }
}

void ThemeManager::savePreference() const {
    const QString iniPath = QCoreApplication::applicationDirPath() + QStringLiteral("/studio_gui.ini");
    QSettings settings(iniPath, QSettings::IniFormat);
    settings.setValue(QStringLiteral("ui/theme"), mode_ == ThemeMode::Dark ? QStringLiteral("dark") : QStringLiteral("light"));
}

ThemeMode ThemeManager::loadPreference() {
    const QString iniPath = QCoreApplication::applicationDirPath() + QStringLiteral("/studio_gui.ini");
    QSettings settings(iniPath, QSettings::IniFormat);
    if (const QString val = settings.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString().trimmed().toLower(); val == QStringLiteral("light")) {
        return ThemeMode::Light;
    }
    return ThemeMode::Dark;
}