#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// Проекты: клиент видит свои, звукорежиссёр — по своим сеансам, администратор — все. Этапы продвигают сотрудники.
class ProjectsPage : public PageBase {
    Q_OBJECT
public:
    ProjectsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    int selectedId() const;
    void createProject();
    void advance();
    void removeProject();

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
    QWidget* bar_ = nullptr;
};
