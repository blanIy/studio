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
    const auto it = currentTokens_.constFind(token);
    if (it != currentTokens_.constEnd()) {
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
    setMode(mode_ == ThemeMode::Dark ? ThemeMode::Light : ThemeMode::Dark);
}

QHash<QString, QColor> ThemeManager::tokensFor(ThemeMode m) const {
    if (m == ThemeMode::Dark) {
        return {
            {QStringLiteral("bg"), QColor(QStringLiteral("#121318"))},
            {QStringLiteral("surface"), QColor(QStringLiteral("#1a1c24"))},
            {QStringLiteral("surface2"), QColor(QStringLiteral("#232631"))},
            {QStringLiteral("border"), QColor(QStringLiteral("#323646"))},
            {QStringLiteral("text"), QColor(QStringLiteral("#ecebf2"))},
            {QStringLiteral("muted"), QColor(QStringLiteral("#9b97ad"))},
            {QStringLiteral("accent"), QColor(QStringLiteral("#9b6dff"))},
            {QStringLiteral("accent_hover"), QColor(QStringLiteral("#b18cff"))},
            {QStringLiteral("on_accent"), QColor(QStringLiteral("#ffffff"))},
            {QStringLiteral("success"), QColor(QStringLiteral("#3ecf8e"))},
            {QStringLiteral("warning"), QColor(QStringLiteral("#f5a524"))},
            {QStringLiteral("danger"), QColor(QStringLiteral("#f0506e"))},
            {QStringLiteral("info"), QColor(QStringLiteral("#5aa9ff"))},
            {QStringLiteral("hero_from"), QColor(QStringLiteral("#291c47"))},
            {QStringLiteral("hero_to"), QColor(QStringLiteral("#121318"))}
        };
    }

    return {
        {QStringLiteral("bg"), QColor(QStringLiteral("#f5f4f8"))},
        {QStringLiteral("surface"), QColor(QStringLiteral("#ffffff"))},
        {QStringLiteral("surface2"), QColor(QStringLiteral("#eeecf4"))},
        {QStringLiteral("border"), QColor(QStringLiteral("#dcd8e8"))},
        {QStringLiteral("text"), QColor(QStringLiteral("#1b1926"))},
        {QStringLiteral("muted"), QColor(QStringLiteral("#635e75"))},
        {QStringLiteral("accent"), QColor(QStringLiteral("#6d3df2"))},
        {QStringLiteral("accent_hover"), QColor(QStringLiteral("#5828dc"))},
        {QStringLiteral("on_accent"), QColor(QStringLiteral("#ffffff"))},
        {QStringLiteral("success"), QColor(QStringLiteral("#1b8a5a"))},
        {QStringLiteral("warning"), QColor(QStringLiteral("#b7791f"))},
        {QStringLiteral("danger"), QColor(QStringLiteral("#c92a4a"))},
        {QStringLiteral("info"), QColor(QStringLiteral("#1c6fd1"))},
        {QStringLiteral("hero_from"), QColor(QStringLiteral("#ebe3ff"))},
        {QStringLiteral("hero_to"), QColor(QStringLiteral("#d8caff"))}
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
    const QString val = settings.value(QStringLiteral("ui/theme"), QStringLiteral("dark")).toString().trimmed().toLower();
    if (val == QStringLiteral("light")) {
        return ThemeMode::Light;
    }
    return ThemeMode::Dark;
}