#pragma once
#include "PageBase.h"
#include "ReportService.h"

class QDateEdit;
class QGridLayout;
class QLabel;
class QTableWidget;
class QTabWidget;
class AppContext;
class BarChart;
class ThemeManager;

// «Отчёты» (администратор): выручка, оплата труда, результат студии, эффективность подбора, журнал поломок.
class ReportsPage : public PageBase {
    Q_OBJECT
public:
    ReportsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    QWidget* buildRevenueTab();
    QWidget* buildPayrollTab();
    QWidget* buildResultTab();
    QWidget* buildEfficiencyTab();
    QWidget* buildFailuresTab();
    void fillRevenue(const DateTime& from, const DateTime& to);
    void fillPayroll(const DateTime& from, const DateTime& to);
    void fillResult(const DateTime& from, const DateTime& to);
    void fillEfficiency(const DateTime& from, const DateTime& to);
    void fillFailures(const DateTime& from, const DateTime& to);
    void fillEngineerDays(const EfficiencyReport& report);

    AppContext& context_;
    ThemeManager& themeManager_;
    QDateEdit* from_ = nullptr;
    QDateEdit* to_ = nullptr;
    QLabel* revenueSummary_ = nullptr;
    BarChart* chart_ = nullptr;
    QTableWidget* byService_ = nullptr;
    QTableWidget* payroll_ = nullptr;
    QTableWidget* payrollLines_ = nullptr;
    QLabel* payrollTotal_ = nullptr;
    QLabel* resultLabel_ = nullptr;
    QTableWidget* efficiency_ = nullptr;
    QTableWidget* engineerDays_ = nullptr;
    QLabel* efficiencySummary_ = nullptr;
    QTableWidget* failures_ = nullptr;
    PayrollSheet sheet_;
};
