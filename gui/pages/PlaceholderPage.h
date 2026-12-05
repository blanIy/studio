#pragma once
#include <QString>
#include <QWidget>

class ThemeManager;

class PlaceholderPage : public QWidget {
    Q_OBJECT
public:
    PlaceholderPage(const QString& sectionTitle,
        int targetStage,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);
};