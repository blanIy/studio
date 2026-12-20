#include "TabHostPage.h"

#include <QTabWidget>
#include <QVBoxLayout>


TabHostPage::TabHostPage(QWidget* parent) : PageBase(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 8, 0, 0);
    tabs_ = new QTabWidget(this);
    root->addWidget(tabs_, 1);
}

void TabHostPage::addPage(PageBase* page, const QString& tabTitle) {
    pages_.push_back(page);
    tabs_->addTab(page, tabTitle);
    connect(page, &PageBase::dataChanged, this, &PageBase::dataChanged);
    connect(page, &PageBase::navigateRequested, this, &PageBase::navigateRequested);
}

void TabHostPage::refresh() {
    for (PageBase* p : pages_) p->refresh();
}
