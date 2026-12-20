#pragma once
#include <QDialog>
#include <QString>
#include <vector>

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;
class AppContext;
class ThemeManager;

class ApproveDialog : public QDialog {
    Q_OBJECT
public:
    ApproveDialog(int requestId, AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    int createdSessionId() const noexcept { return createdSessionId_; }

private slots:
    void onAssignmentChanged(int index);
    void onApproveClicked();

private:
    void loadAssignments();
    void populateProducers();
    void rebuildEquipmentForRoom(int roomId);

    int requestId_ = 0;
    int createdSessionId_ = 0;
    AppContext& context_;
    ThemeManager& themeManager_;

    QLabel* summaryLabel_ = nullptr;
    QLabel* noAssignmentsLabel_ = nullptr;
    QComboBox* assignmentCombo_ = nullptr;
    QComboBox* producerCombo_ = nullptr;
    QDateTimeEdit* startEdit_ = nullptr;
    QDoubleSpinBox* hoursSpin_ = nullptr;

    QScrollArea* equipScrollArea_ = nullptr;
    QWidget* equipContainer_ = nullptr;
    QVBoxLayout* equipLayout_ = nullptr;
    std::vector<QCheckBox*> equipCheckboxes_;

    QLabel* errorLabel_ = nullptr;
    QPushButton* approveBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
};