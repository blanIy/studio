#pragma once
#include <QDialog>
#include <QString>

class QComboBox;
class QDateTimeEdit;
class QDoubleSpinBox;
class QLabel;
class QPushButton;
class QSpinBox;
class QTextEdit;
class AppContext;
class ThemeManager;

class BookingFormDialog : public QDialog {
    Q_OBJECT
public:
    explicit BookingFormDialog(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);

    int createdRequestId() const noexcept { return createdRequestId_; }

private slots:
    void onClientChanged(int index);
    void onTypeChanged(int index);
    void onCommentChanged();
    void recalculateEstimate();
    void onSubmitClicked();

private:
    void populateClients();
    void populateProjectsForClient(int clientId);
    void populatePreferences();
    void setFieldError(const QString& text);
    void clearFieldError();

    AppContext& context_;
    ThemeManager& themeManager_;
    bool isAdmin_ = false;
    int createdRequestId_ = 0;

    QComboBox* clientCombo_ = nullptr;
    QLabel* clientRowLabel_ = nullptr;
    QComboBox* typeCombo_ = nullptr;
    QComboBox* projectCombo_ = nullptr;
    QLabel* paramLabel_ = nullptr;
    QSpinBox* paramSpin_ = nullptr;
    QDateTimeEdit* startEdit_ = nullptr;
    QDoubleSpinBox* hoursSpin_ = nullptr;
    QComboBox* roomCombo_ = nullptr;
    QComboBox* engineerCombo_ = nullptr;
    QTextEdit* commentEdit_ = nullptr;
    QLabel* counterLabel_ = nullptr;

    QPushButton* submitBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
    struct FeedbackControls {
        QLabel* estimateValueLabel_ = nullptr;
        QLabel* estimateNoteLabel_ = nullptr;
        QLabel* errorLabel_ = nullptr;
    };
    FeedbackControls feedback_;


};