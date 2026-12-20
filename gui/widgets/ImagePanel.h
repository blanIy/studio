#pragma once
#include <QPixmap>
#include <QSize>
#include <QString>
#include <QWidget>

class QPainter;
class QPaintEvent;
class QRectF;
class ThemeManager;

class ImagePanel : public QWidget {
    Q_OBJECT
public:
    ImagePanel(const QString& imageName, ThemeManager& themeManager, QWidget* parent = nullptr);

    QSize sizeHint() const override;
    // ширина/высота: при заданном значении высота следует за шириной (для карточек услуг 16:9)
    void setAspectRatio(double widthOverHeight);
    bool hasHeightForWidth() const override;
    int heightForWidth(int w) const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private slots:
    void reloadImage();

private:
    void drawFallbackArtwork(QPainter& painter, const QRectF& bounds) const;

    QString imageName_;
    ThemeManager& themeManager_;
    QPixmap pixmap_;
    double aspectRatio_ = 0.0;
};