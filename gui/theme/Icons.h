#pragma once
#include <QColor>
#include <QIcon>
#include <QString>

class Icons {
public:
    static QIcon get(const QString& name, const QColor& color, int px = 24);
};