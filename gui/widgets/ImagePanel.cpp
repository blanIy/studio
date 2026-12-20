#include "ImagePanel.h"

#include <cmath>

#include <QCoreApplication>
#include <QFile>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPaintEvent>
#include <QRectF>
#include <QSizePolicy>

#include "ThemeManager.h"

ImagePanel::ImagePanel(const QString& imageName, ThemeManager& themeManager, QWidget* parent)
    : QWidget(parent),
    imageName_(imageName),
    themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    connect(&themeManager_, &ThemeManager::themeChanged, this, [this](ThemeMode) {
        reloadImage();
        update();
        });

    reloadImage();
}

QSize ImagePanel::sizeHint() const {
    return QSize(360, 170);
}

void ImagePanel::setAspectRatio(double widthOverHeight) {
    aspectRatio_ = widthOverHeight;
    updateGeometry();
}

bool ImagePanel::hasHeightForWidth() const {
    return aspectRatio_ > 0.0;
}

int ImagePanel::heightForWidth(int w) const {
    return aspectRatio_ > 0.0 ? static_cast<int>(w / aspectRatio_) : QWidget::heightForWidth(w);
}

void ImagePanel::reloadImage() {
    pixmap_ = QPixmap();
    if (imageName_.isEmpty()) {
        return;
    }

    const QString resPath = QStringLiteral(":/images/") + imageName_;
    if (QFile::exists(resPath)) {
        QPixmap pm(resPath);
        if (!pm.isNull()) {
            pixmap_ = pm;
            return;
        }
    }

    const QString extPath = QCoreApplication::applicationDirPath() + QStringLiteral("/images/") + imageName_;
    if (QFile::exists(extPath)) {
        QPixmap pm(extPath);
        if (!pm.isNull()) {
            pixmap_ = pm;
        }
    }
}

void ImagePanel::drawFallbackArtwork(QPainter& painter, const QRectF& bounds) const {
    const QColor accentBase = themeManager_.color(QStringLiteral("accent"));

    QColor glow1 = accentBase;
    glow1.setAlpha(themeManager_.mode() == ThemeMode::Dark ? 30 : 24);
    painter.setPen(Qt::NoPen);
    painter.setBrush(glow1);
    const qreal r1 = qMax(60.0, bounds.height() * 0.65);
    painter.drawEllipse(QPointF(bounds.right() - r1 * 0.25, bounds.top() + r1 * 0.25), r1, r1);

    QColor glow2 = accentBase;
    glow2.setAlpha(themeManager_.mode() == ThemeMode::Dark ? 22 : 18);
    painter.setBrush(glow2);
    const qreal r2 = qMax(45.0, bounds.height() * 0.45);
    painter.drawEllipse(QPointF(bounds.right() - r1 * 0.85, bounds.bottom() - r2 * 0.2), r2, r2);

    const qreal bandTop = bounds.top() + bounds.height() * (2.0 / 3.0);
    const qreal bandHeight = qMax(16.0, bounds.bottom() - bandTop - 12.0);
    const qreal availableWidth = qMax(0.0, bounds.width() - 32.0);

    constexpr qreal barWidth = 6.0;
    constexpr qreal barGap = 6.0;
    constexpr qreal step = barWidth + barGap;
    const int barCount = static_cast<int>(availableWidth / step);

    if (barCount <= 0) {
        return;
    }

    const qreal totalBarsWidth = barCount * barWidth + (barCount - 1) * barGap;
    const qreal startX = bounds.right() - 16.0 - totalBarsWidth;

    for (int i = 0; i < barCount; ++i) {
        const double t = static_cast<double>(i);
        const double waveA = 0.5 + 0.5 * std::sin(t * 0.42);
        const double waveB = 0.5 + 0.5 * std::cos(t * 0.19 + 0.8);
        const double normH = 0.22 + 0.78 * (0.65 * waveA + 0.35 * waveB);

        const qreal h = qMax(6.0, bandHeight * normH);
        const qreal x = startX + i * step;
        const qreal y = bounds.bottom() - 10.0 - h;

        QColor barCol = accentBase;
        const int alpha = 64 + static_cast<int>(50.0 * normH);
        barCol.setAlpha(alpha);

        painter.setBrush(barCol);
        painter.drawRoundedRect(QRectF(x, y, barWidth, h), 3.0, 3.0);
    }
}

void ImagePanel::paintEvent(QPaintEvent* event) {
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    constexpr qreal radius = 12.0;

    QPainterPath clipPath;
    clipPath.addRoundedRect(bounds, radius, radius);
    painter.setClipPath(clipPath);

    const QColor fromCol = themeManager_.color(QStringLiteral("hero_from"));
    const QColor toCol = themeManager_.color(QStringLiteral("hero_to"));

    QLinearGradient grad(bounds.topLeft(), bounds.bottomRight());
    grad.setColorAt(0.0, fromCol);
    grad.setColorAt(1.0, toCol);
    painter.fillRect(bounds, grad);

    if (!pixmap_.isNull() && width() > 0 && height() > 0) {
        const QSize targetSize = size();
        const QPixmap scaled = pixmap_.scaled(targetSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int x = (targetSize.width() - scaled.width()) / 2;
        const int y = (targetSize.height() - scaled.height()) / 2;
        painter.drawPixmap(x, y, scaled);

        QColor topOverlay = themeManager_.color(QStringLiteral("bg"));
        QColor bottomOverlay = themeManager_.color(QStringLiteral("bg"));
        if (themeManager_.mode() == ThemeMode::Dark) {
            topOverlay.setAlpha(120);
            bottomOverlay.setAlpha(210);
        }
        else {
            topOverlay.setAlpha(80);
            bottomOverlay.setAlpha(170);
        }

        QLinearGradient overlay(bounds.topLeft(), bounds.bottomLeft());
        overlay.setColorAt(0.0, topOverlay);
        overlay.setColorAt(1.0, bottomOverlay);
        painter.fillRect(bounds, overlay);
    }
    else {
        drawFallbackArtwork(painter, bounds);
    }

    painter.setClipping(false);
    painter.setPen(QPen(themeManager_.color(QStringLiteral("border")), 1.0));
    painter.drawRoundedRect(bounds, radius, radius);
}