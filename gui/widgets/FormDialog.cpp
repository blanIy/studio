#include "FormDialog.h"
#include "OperationBoundary.h"

#include <memory>
#include <exception>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTextEdit>
#include <QVBoxLayout>

#include "Format.h"
#include "UiKit.h"

FormDialog::FormDialog(const QString& title, QWidget* parent) : QDialog(parent) {
    setWindowTitle(title);
    setMinimumWidth(460);
    auto* root = new QVBoxLayout(this);
    root->setSpacing(12);
    auto formOwner = std::make_unique<QFormLayout>();
    form_ = formOwner.get();
    form_->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form_->setVerticalSpacing(10);
    root->addLayout(formOwner.release());
    error_ = ui::label(QString(), nullptr, this);
    error_->setProperty("state", QStringLiteral("danger"));
    error_->hide();
    root->addWidget(error_);

    auto* buttons = new QDialogButtonBox(this);
    ok_ = buttons->addButton(Format::ru("Сохранить"), QDialogButtonBox::AcceptRole);
    ok_->setProperty("variant", QStringLiteral("primary"));
    QPushButton* cancel = buttons->addButton(Format::ru("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", QStringLiteral("secondary"));
    root->addWidget(buttons);
    connect(ok_, &QPushButton::clicked, this, &FormDialog::onOk);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void FormDialog::setOkText(const QString& text) {
    ok_->setText(text);
}

QLineEdit* FormDialog::addText(const QString& label, const QString& initial, const QString& placeholder) {
    auto* e = new QLineEdit(initial, this);
    e->setPlaceholderText(placeholder);
    form_->addRow(label, e);
    return e;
}

QTextEdit* FormDialog::addMemo(const QString& label, const QString& initial) {
    auto* e = new QTextEdit(this);
    e->setPlainText(initial);
    e->setMaximumHeight(110);
    form_->addRow(label, e);
    return e;
}

QDoubleSpinBox* FormDialog::addNumber(const QString& label, double min, double max, double initial, int decimals, const QString& suffix) {
    auto* s = new QDoubleSpinBox(this);
    s->setRange(min, max);
    s->setDecimals(decimals);
    s->setValue(initial);
    s->setSuffix(suffix);
    form_->addRow(label, s);
    return s;
}

QSpinBox* FormDialog::addInt(const QString& label, int min, int max, int initial) {
    auto* s = new QSpinBox(this);
    s->setRange(min, max);
    s->setValue(initial);
    form_->addRow(label, s);
    return s;
}

QComboBox* FormDialog::addCombo(const QString& label, const std::vector<std::pair<QString, QVariant>>& items, const QVariant& current) {
    auto* c = new QComboBox(this);
    for (const auto& [text, data] : items) c->addItem(text, data);
    if (current.isValid()) {
        const int idx = c->findData(current);
        if (idx >= 0) c->setCurrentIndex(idx);
    }
    form_->addRow(label, c);
    return c;
}

QCheckBox* FormDialog::addCheck(const QString& label, const QString& text, bool checked) {
    auto* c = new QCheckBox(text, this);
    c->setChecked(checked);
    form_->addRow(label, c);
    return c;
}

void FormDialog::addWidget(const QString& label, QWidget* w) {
    form_->addRow(label, w);
}

void FormDialog::addNote(const QString& text) {
    form_->addRow(ui::label(text, "caption", this));
}

void FormDialog::onOk() {
    error_->hide();
    if (applier_) {
        if (!operation::run([this]() {
            applier_();
        }, [this](const std::exception& e) {
            error_->setText(Format::qs(e.what()));
            error_->show();
        })) return;
    }
    accept();
}
