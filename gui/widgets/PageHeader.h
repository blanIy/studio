#pragma once
#include <QString>
#include <QWidget>

class QLabel;

class PageHeader : public QWidget {
    Q_OBJECT
public:
    explicit PageHeader(const QString& title,
        const QString& subtitle = QString(),
        QWidget* actions = nullptr,
        QWidget* parent = nullptr);

    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);

private:
    QLabel* titleLabel_ = nullptr;
    QLabel* subtitleLabel_ = nullptr;
};