#pragma once
#include <vector>

#include "PageBase.h"

class QTabWidget;

// Страница из нескольких вкладок-страниц: пересылает обновление и сигналы дочерних страниц.
class TabHostPage : public PageBase {
    Q_OBJECT
public:
    explicit TabHostPage(QWidget* parent = nullptr);
    void addPage(PageBase* page, const QString& tabTitle);
    void refresh() override;

private:
    QTabWidget* tabs_ = nullptr;
    std::vector<PageBase*> pages_;
};
