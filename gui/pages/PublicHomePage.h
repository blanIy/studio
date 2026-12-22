#pragma once
#include <QWidget>

#include "PageBase.h"
#include <vector>

#include "User.h"

class QGridLayout;
class QPushButton;
class QResizeEvent;
class AppContext;
class ImagePanel;
class MetricCard;
class ThemeManager;

class PublicHomePage : public PageBase {
    Q_OBJECT
public:
    explicit PublicHomePage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh() override;

signals:
    void loginRequested(Role initialRole);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void clearMetricCards();
    void relayoutCards(QGridLayout* grid, const std::vector<QWidget*>& items) const;

    AppContext& context_;
    ThemeManager& themeManager_;
    ImagePanel* heroBanner_ = nullptr;
    QPushButton* loginBtn_ = nullptr;
    QPushButton* bookBtn_ = nullptr;
    QGridLayout* servicesGrid_ = nullptr;
    QGridLayout* stepsGrid_ = nullptr;
    QGridLayout* statsGrid_ = nullptr;
    std::vector<QWidget*> serviceCards_;
    std::vector<QWidget*> stepCards_;
    std::vector<QWidget*> metricCards_;
};