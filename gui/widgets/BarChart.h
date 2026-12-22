#pragma once
#include <vector>

#include <QString>
#include <QWidget>

class ThemeManager;

// Простая столбчатая диаграмма (например, выручка по дням). Цвета берутся из темы.
class BarChart : public QWidget {
    Q_OBJECT
public:
    explicit BarChart(ThemeManager& themeManager, QWidget* parent = nullptr);
    void setData(std::vector<std::pair<QString, double>> data, const QString& unit);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    ThemeManager& themeManager_;
    std::vector<std::pair<QString, double>> data_;
    QString unit_;
};
