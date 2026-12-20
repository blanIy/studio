#pragma once
#include "PageBase.h"

class QComboBox;
class QLineEdit;
class QTableWidget;
class AppContext;

// «Журнал действий» (администратор): кто, когда и что сделал, с фильтрами.
class AuditPage : public PageBase {
    Q_OBJECT
public:
    explicit AuditPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    AppContext& context_;
    QComboBox* category_ = nullptr;
    QLineEdit* text_ = nullptr;
    QLineEdit* actor_ = nullptr;
    QTableWidget* table_ = nullptr;
};
