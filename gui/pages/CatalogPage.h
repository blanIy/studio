#pragma once
#include <map>
#include <vector>

#include <QWidget>

#include "PageBase.h"

class QGridLayout;
class QScrollArea;
class AppContext;
class Service;
class ThemeManager;

// Каталог услуг для гостя и клиента: карточки с фото, описанием, тарифами и кнопкой заказа.
class CatalogPage : public PageBase {
    Q_OBJECT
public:
    CatalogPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    void refresh() override;
    void scrollToService(int serviceId);

signals:
    void guestOrderRequested(int serviceId);  // гость нажал «Записаться»: окно предложит войти

public slots:
    void orderService(int serviceId);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    std::vector<const Service*> sellable() const;
    QWidget* buildCard(const Service& s);
    void reflow();

    AppContext& context_;
    ThemeManager& themeManager_;
    QScrollArea* scroll_ = nullptr;
    QWidget* container_ = nullptr;
    QGridLayout* grid_ = nullptr;
    std::vector<QWidget*> cards_;
    std::map<int, QWidget*> cardById_;
    int columns_ = 0;
};
