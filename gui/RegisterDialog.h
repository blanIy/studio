#pragma once
#include <QDialog>
#include <QString>
#include <vector>

class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;
class AppContext;
class PasswordField;
class ThemeManager;

class RegisterDialog : public QDialog {
    Q_OBJECT
public:
    RegisterDialog(AppContext& context,
        ThemeManager& themeManager,
        bool bootstrapMode,
        QWidget* parent = nullptr);

    QString createdLogin() const { return createdLogin_; }

private slots:
    void onSubmitClicked();
    void updatePasswordHints();

private:
    static void setRuleLabelState(QLabel* label, const QString& text, bool ok);
    void clearRuleLabels();

    AppContext& context_;
    ThemeManager& themeManager_;
    bool bootstrapMode_ = false;
    QString createdLogin_;

    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* emailEdit_ = nullptr;
    QLineEdit* phoneEdit_ = nullptr;
    QLineEdit* bandEdit_ = nullptr;
    QLineEdit* loginEdit_ = nullptr;
    PasswordField* passwordEdit_ = nullptr;
    PasswordField* confirmEdit_ = nullptr;
    QVBoxLayout* rulesLayout_ = nullptr;
    QLabel* strengthLabel_ = nullptr;
    std::vector<QLabel*> ruleLabels_;
    QLabel* errorLabel_ = nullptr;
    QPushButton* submitBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
};