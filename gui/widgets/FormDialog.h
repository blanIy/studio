#pragma once
#include <functional>

#include <QDialog>
#include <QString>
#include <QVariant>
#include <utility>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QSpinBox;
class QTextEdit;

// Универсальная форма: поля добавляются по одному, кнопка «Сохранить» вызывает applier.
// Исключение внутри applier не закрывает диалог, а показывает текст ошибки под формой.
class FormDialog : public QDialog {
    Q_OBJECT
public:
    explicit FormDialog(const QString& title, QWidget* parent = nullptr);

    QLineEdit* addText(const QString& label, const QString& initial = QString(), const QString& placeholder = QString());
    QTextEdit* addMemo(const QString& label, const QString& initial = QString());
    QDoubleSpinBox* addNumber(const QString& label, double min, double max, double initial, int decimals = 2, const QString& suffix = QString());
    QSpinBox* addInt(const QString& label, int min, int max, int initial);
    QComboBox* addCombo(const QString& label, const std::vector<std::pair<QString, QVariant>>& items, const QVariant& current = QVariant());
    QCheckBox* addCheck(const QString& label, const QString& text, bool checked);
    void addWidget(const QString& label, QWidget* w);
    void addNote(const QString& text);

    void setApplier(std::function<void()> applier) { applier_ = std::move(applier); }
    void setOkText(const QString& text);

private:
    void onOk();

    QFormLayout* form_ = nullptr;
    QLabel* error_ = nullptr;
    QPushButton* ok_ = nullptr;
    std::function<void()> applier_;
};
