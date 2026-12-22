#pragma once
#include <QPixmap>
#include <QString>
#include <QToolButton>

class QMenu;
class ThemeManager;

class UserChip final : public QToolButton {
    Q_OBJECT
public:
    UserChip(const QString& displayName,
        const QString& roleText,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void setUserInfo(const QString& displayName, const QString& roleText);

signals:
    void profileRequested();
    void aboutRequested();
    void logoutRequested();

private slots:
    void rebuildAppearance();

private:
    static QString makeInitials(const QString& source);
    QPixmap renderAvatarPixmap() const;

    QString displayName_;
    QString roleText_;
    ThemeManager& themeManager_;
    QMenu* menu_ = nullptr;
};