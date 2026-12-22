#pragma once
#include <QWidget>

#include "PageBase.h"
#include <vector>

class QGridLayout;
class QPixmap;
class QResizeEvent;
class QString;
class AppContext;
class EmptyState;
class ThemeManager;

class TeamPage final : public PageBase {
    Q_OBJECT
public:
    explicit TeamPage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh() override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    static QString initialsFromName(const QString& name);
    QPixmap makeAvatar(const QString& name) const;
    void clearCards();
    void relayoutCards();

    AppContext& context_;
    ThemeManager& themeManager_;
    QGridLayout* grid_ = nullptr;
    std::vector<QWidget*> cards_;
    EmptyState* emptyState_ = nullptr;
};