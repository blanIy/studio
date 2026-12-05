#include "Icons.h"

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

namespace {

    QByteArray loadSvgData(const QString& name) {
        if (name == QStringLiteral("logo")) {
            const QString externalLogo = QCoreApplication::applicationDirPath() + QStringLiteral("/images/logo.svg");
            QFile extFile(externalLogo);
            if (extFile.exists() && extFile.open(QIODevice::ReadOnly)) {
                return extFile.readAll();
            }
            QFile resCustomLogo(QStringLiteral(":/images/logo.svg"));
            if (resCustomLogo.exists() && resCustomLogo.open(QIODevice::ReadOnly)) {
                return resCustomLogo.readAll();
            }
        }

        QFile iconFile(QStringLiteral(":/icons/") + name + QStringLiteral(".svg"));
        if (iconFile.open(QIODevice::ReadOnly)) {
            return iconFile.readAll();
        }
        return {};
    }

}

QIcon Icons::get(const QString& name, const QColor& color, int px) {
    const qreal dpr = qApp ? qApp->devicePixelRatio() : 1.0;
    const QString hex = color.name(QColor::HexRgb);
    const QString cacheKey = QStringLiteral("%1|%2|%3|%4")
        .arg(name, hex)
        .arg(px)
        .arg(qRound(dpr * 100.0));

    static QHash<QString, QIcon> cache;
    const auto cachedIt = cache.constFind(cacheKey);
    if (cachedIt != cache.constEnd()) {
        return cachedIt.value();
    }

    QByteArray svgBytes = loadSvgData(name);
    if (svgBytes.isEmpty()) {
        qWarning("Icon not found: %s", qPrintable(name));
        return QIcon();
    }

    svgBytes.replace("currentColor", hex.toUtf8());

    QSvgRenderer renderer(svgBytes);
    if (!renderer.isValid()) {
        qWarning("Invalid SVG data for icon: %s", qPrintable(name));
        return QIcon();
    }

    const int targetPx = qMax(1, qRound(px * dpr));
    QPixmap pixmap(targetPx, targetPx);
    pixmap.fill(Qt::transparent);
    pixmap.setDevicePixelRatio(dpr);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    renderer.render(&painter, QRectF(0.0, 0.0, static_cast<qreal>(px), static_cast<qreal>(px)));
    painter.end();

    QIcon icon(pixmap);
    cache.insert(cacheKey, icon);
    return icon;
}