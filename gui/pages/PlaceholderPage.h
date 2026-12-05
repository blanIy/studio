#pragma once
#include <QString>
#include <QWidget>

class PlaceholderPage : public QWidget {
    Q_OBJECT
public:
    PlaceholderPage(const QString& sectionTitle, int targetStage, QWidget* parent = nullptr);
};