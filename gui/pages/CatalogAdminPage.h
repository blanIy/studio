#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// «Каталог услуг» (администратор): услуги, их описание, порядок, активность и тарифы.
class CatalogAdminPage : public PageBase {
    Q_OBJECT
public:
    CatalogAdminPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    int selectedId() const;
    void createService();
    void editService();
    void toggleActive();
    void removeService();
    void editTariffs();
    bool editTariff(int serviceId, int tariffId, QWidget* parent);

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
};
