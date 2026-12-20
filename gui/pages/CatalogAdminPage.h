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

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
};
