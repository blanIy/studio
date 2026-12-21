#include "BarChart.h"

#include <algorithm>

#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>

#include "Format.h"
#include "ThemeManager.h"

namespace {
constexpr int kMargin = 12;
constexpr int kAxisHeight = 22;
constexpr int kMinHeight = 190;
constexpr int kBarRadius = 3;
}

BarChart::BarChart(ThemeManager& themeManager, QWidget* parent) : QWidget(parent), themeManager_(themeManager) {
    setMinimumHeight(kMinHeight);
    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) { update(); });
}

void BarChart::setData(std::vector<std::pair<QString, double>> data, const QString& unit) {
    data_ = std::move(data);
    unit_ = unit;
    update();
}

QSize BarChart::sizeHint() const {
    return QSize(480, kMinHeight);
}

void BarChart::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QColor text = themeManager_.color(QStringLiteral("muted"));
    const QColor accent = themeManager_.color(QStringLiteral("accent"));
    const QColor border = themeManager_.color(QStringLiteral("border"));

    const QRect area = rect().adjusted(kMargin, kMargin, -kMargin, -kMargin - kAxisHeight);
    p.setPen(border);
    p.drawLine(area.bottomLeft(), area.bottomRight());
    if (data_.empty()) {
        p.setPen(text);
        p.drawText(rect(), Qt::AlignCenter, Format::ru("Нет данных за период"));
        return;
    }
    double maxValue = 0.0;
    for (const auto& [label, value] : data_) maxValue = std::max(maxValue, value);
    p.setPen(text);
    p.drawText(QRect(area.left(), 0, area.width(), kMargin + 4), Qt::AlignLeft | Qt::AlignTop,
               Format::ru("Максимум: %1").arg(Format::money(maxValue)));
    if (maxValue <= 0.0) maxValue = 1.0;

    const auto n = static_cast<int>(data_.size());
    const double slot = static_cast<double>(area.width()) / n;
    const double barWidth = std::max(2.0, slot * 0.7);
    const int labelEvery = std::max(1, static_cast<int>(std::ceil(QFontMetrics(font()).horizontalAdvance(QStringLiteral("00.00 ")) / slot)));
    for (int i = 0; i < n; ++i) {
        const double h = (area.height() - 16) * data_[static_cast<std::size_t>(i)].second / maxValue;
        const QRectF bar(area.left() + i * slot + (slot - barWidth) / 2.0, area.bottom() - h, barWidth, h);
        QPainterPath path;
        path.addRoundedRect(bar, kBarRadius, kBarRadius);
        p.fillPath(path, accent);
        if (i % labelEvery == 0) {
            p.setPen(text);
            p.drawText(QRectF(area.left() + i * slot - slot, area.bottom() + 2, slot * 3, kAxisHeight), Qt::AlignHCenter | Qt::AlignTop,
                       data_[static_cast<std::size_t>(i)].first);
        }
    }
}
