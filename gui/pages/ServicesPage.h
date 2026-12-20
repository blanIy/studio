#pragma once
#include <QWidget>

class QComboBox;
class QDoubleSpinBox;
class QFrame;
class QLabel;
class QSpinBox;
class QTableWidget;
class AppContext;
class EmptyState;
class ThemeManager;

class ServicesPage : public QWidget {
    Q_OBJECT
public:
    explicit ServicesPage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh();

private slots:
    void recalculateCalculator();

private:
    void populateCalculatorSelectors();

    AppContext& context_;
    ThemeManager& themeManager_;
    QWidget* contentContainer_ = nullptr;
    QLabel* roomsTitle_ = nullptr;
    QTableWidget* roomsTable_ = nullptr;
    QLabel* engineersTitle_ = nullptr;
    QTableWidget* engineersTable_ = nullptr;
    QFrame* noteCard_ = nullptr;
    EmptyState* emptyState_ = nullptr;

    QFrame* calcCard_ = nullptr;
    QComboBox* calcTypeCombo_ = nullptr;
    QComboBox* calcRoomCombo_ = nullptr;
    QComboBox* calcEngineerCombo_ = nullptr;
    QDoubleSpinBox* calcHoursSpin_ = nullptr;
    QSpinBox* calcParamSpin_ = nullptr;
    QLabel* calcParamLabel_ = nullptr;
    QLabel* calcResultLabel_ = nullptr;
    QLabel* calcSubLabel_ = nullptr;
};