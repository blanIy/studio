#include "RequestsPage.h"

#include <memory>
#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSizePolicy>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "AppContext.h"
#include "ApproveDialog.h"
#include "BookingFormDialog.h"
#include "BookingRequest.h"
#include "EmptyState.h"
#include "Exceptions.h"
#include "PageHeader.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Studio.h"
#include "ThemeManager.h"
#include "User.h"
#include "Utils.h"

namespace {

    QTableWidget* createRequestsTable(QWidget* parent, bool isAdmin) {
        auto* tbl = new QTableWidget(parent);
        if (isAdmin) {
            tbl->setColumnCount(8);
            tbl->setHorizontalHeaderLabels({
                QString::fromUtf8("ID"),
                QString::fromUtf8("Клиент"),
                QString::fromUtf8("Тип"),
                QString::fromUtf8("Проект"),
                QString::fromUtf8("Желаемое время"),
                QString::fromUtf8("Часы"),
                QString::fromUtf8("Статус"),
                QString::fromUtf8("Примечание / Сессия")
                });
        }
        else {
            tbl->setColumnCount(7);
            tbl->setHorizontalHeaderLabels({
                QString::fromUtf8("ID"),
                QString::fromUtf8("Тип"),
                QString::fromUtf8("Проект"),
                QString::fromUtf8("Желаемое время"),
                QString::fromUtf8("Часы"),
                QString::fromUtf8("Статус"),
                QString::fromUtf8("Комментарий / Решение")
                });
        }
        tbl->setAlternatingRowColors(true);
        tbl->setShowGrid(false);
        tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
        tbl->setSelectionMode(QAbstractItemView::SingleSelection);
        tbl->verticalHeader()->setVisible(false);
        tbl->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
        tbl->horizontalHeader()->setStretchLastSection(true);
        tbl->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        return tbl;
    }

}

RequestsPage::RequestsPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : QWidget(parent), context_(context), themeManager_(themeManager) {
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 24);
    rootLayout->setSpacing(14);

    auto* topActions = new QWidget(this);
    auto* topLayout = new QHBoxLayout(topActions);
    topLayout->setContentsMargins(0, 0, 0, 0);
    topLayout->setSpacing(8);

    newRequestBtn_ = new QPushButton(QString::fromUtf8("Новая заявка"), topActions);
    newRequestBtn_->setProperty("variant", QStringLiteral("primary"));
    topLayout->addWidget(newRequestBtn_);

    auto* header = new PageHeader(
        QString::fromUtf8("Заявки на бронирование"),
        QString::fromUtf8("Создание, согласование и управление заявками на сессии"),
        topActions,
        this);
    rootLayout->addWidget(header);

    clientView_ = new QWidget(this);
    clientView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* clientLayout = new QVBoxLayout(clientView_);
    clientLayout->setContentsMargins(0, 0, 0, 0);
    clientLayout->setSpacing(10);

    clientTable_ = createRequestsTable(clientView_, false);
    clientLayout->addWidget(clientTable_, 1);

    clientEmpty_ = new EmptyState(
        QStringLiteral("inbox"),
        QString::fromUtf8("Заявок пока нет"),
        QString::fromUtf8("Нажмите «Новая заявка», чтобы отправить запрос на бронирование."),
        themeManager_,
        clientView_);
    clientLayout->addWidget(clientEmpty_, 1);

    auto clientBtnsOwner = std::make_unique<QHBoxLayout>();
    auto* clientBtns = clientBtnsOwner.get();
    clientBtns->addStretch(1);
    cancelBtn_ = new QPushButton(QString::fromUtf8("Отменить"), clientView_);
    cancelBtn_->setProperty("variant", QStringLiteral("danger"));
    clientBtns->addWidget(cancelBtn_);
    clientLayout->addLayout(clientBtnsOwner.release());

    rootLayout->addWidget(clientView_, 1);

    adminView_ = new QWidget(this);
    adminView_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    auto* adminLayout = new QVBoxLayout(adminView_);
    adminLayout->setContentsMargins(0, 0, 0, 0);
    adminLayout->setSpacing(10);

    adminTabs_ = new QTabWidget(adminView_);
    adminTabs_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto* pendingTab = new QWidget(adminTabs_);
    auto* pendingTabLayout = new QVBoxLayout(pendingTab);
    pendingTabLayout->setContentsMargins(12, 12, 12, 12);
    pendingTable_ = createRequestsTable(pendingTab, true);
    pendingTabLayout->addWidget(pendingTable_, 1);
    pendingEmpty_ = new EmptyState(
        QStringLiteral("inbox"),
        QString::fromUtf8("Очередь заявок пуста"),
        QString::fromUtf8("Нет ожидающих заявок на рассмотрение."),
        themeManager_,
        pendingTab);
    pendingTabLayout->addWidget(pendingEmpty_, 1);
    adminTabs_->addTab(pendingTab, QString::fromUtf8("Ожидают"));

    auto* allTab = new QWidget(adminTabs_);
    auto* allTabLayout = new QVBoxLayout(allTab);
    allTabLayout->setContentsMargins(12, 12, 12, 12);
    allTable_ = createRequestsTable(allTab, true);
    allTabLayout->addWidget(allTable_, 1);
    allEmpty_ = new EmptyState(
        QStringLiteral("inbox"),
        QString::fromUtf8("Заявок нет"),
        QString::fromUtf8("В системе пока не зарегистрировано ни одной заявки."),
        themeManager_,
        allTab);
    allTabLayout->addWidget(allEmpty_, 1);
    adminTabs_->addTab(allTab, QString::fromUtf8("Все"));

    adminLayout->addWidget(adminTabs_, 1);

    auto adminBtnsOwner = std::make_unique<QHBoxLayout>();
    auto* adminBtns = adminBtnsOwner.get();
    adminBtns->setSpacing(10);
    adminBtns->addStretch(1);

    rejectBtn_ = new QPushButton(QString::fromUtf8("Отклонить"), adminView_);
    rejectBtn_->setProperty("variant", QStringLiteral("danger"));
    adminBtns->addWidget(rejectBtn_);

    approveBtn_ = new QPushButton(QString::fromUtf8("Одобрить"), adminView_);
    approveBtn_->setProperty("variant", QStringLiteral("primary"));
    adminBtns->addWidget(approveBtn_);

    adminLayout->addLayout(adminBtnsOwner.release());
    rootLayout->addWidget(adminView_, 1);

    connect(newRequestBtn_, &QPushButton::clicked, this, &RequestsPage::onNewRequestClicked);
    connect(cancelBtn_, &QPushButton::clicked, this, &RequestsPage::onCancelClicked);
    connect(approveBtn_, &QPushButton::clicked, this, &RequestsPage::onApproveClicked);
    connect(rejectBtn_, &QPushButton::clicked, this, &RequestsPage::onRejectClicked);
    connect(&themeManager_, &ThemeManager::themeChanged, this, &RequestsPage::refreshThemeColors);
}

QColor RequestsPage::statusColorFor(RequestStatus st) const {
    switch (st) {
        using enum RequestStatus;
    case APPROVED:
        return themeManager_.color(QStringLiteral("success"));
    case PENDING:
        return themeManager_.color(QStringLiteral("warning"));
    case REJECTED:
    case CANCELLED:
    default:
        return themeManager_.color(QStringLiteral("danger"));
    }
}

void RequestsPage::refreshThemeColors() const {
    auto applyCol = [this](const QTableWidget* tbl, int col) {
        if (!tbl) return;
        for (int r = 0; r < tbl->rowCount(); ++r) {
            QTableWidgetItem* it = tbl->item(r, col);
            if (!it) continue;
            const auto st = static_cast<RequestStatus>(it->data(Qt::UserRole).toInt());
            it->setForeground(QBrush(statusColorFor(st)));
        }
        };

    applyCol(clientTable_, 5);
    applyCol(pendingTable_, 6);
    applyCol(allTable_, 6);
}

int RequestsPage::selectedRequestId(const QTableWidget* table) const {
    if (!table) return 0;
    const int row = table->currentRow();
    if (row < 0) return 0;
    const QTableWidgetItem* item = table->item(row, 0);
    return item ? item->text().toInt() : 0;
}

void RequestsPage::populateClientTable(const std::vector<const BookingRequest*>& items) {
    const Studio& st = context_.studio();
    clientTable_->setRowCount(static_cast<int>(items.size()));

    for (int row = 0; row < static_cast<int>(items.size()); ++row) {
        const BookingRequest* r = items[static_cast<std::size_t>(row)];
        const Project* proj = r->getProjectId() != 0 ? st.queries().projects().find(r->getProjectId()) : nullptr;
        QString projTitle;
        if (proj != nullptr) projTitle = QString::fromStdString(proj->getTitle());
        else if (r->getProjectId() == 0) projTitle = QString::fromUtf8("—");
        else projTitle = QString::fromUtf8("Проект #%1").arg(r->getProjectId());

        QString note = QString::fromStdString(r->getComment());
        if (r->getStatus() == RequestStatus::APPROVED && r->getSessionId() != 0) {
            note = QString::fromUtf8("Создана сессия #%1").arg(r->getSessionId());
        }
        else if (r->getStatus() == RequestStatus::REJECTED && !r->getDecisionNote().empty()) {
            note = QString::fromUtf8("Причина: %1").arg(QString::fromStdString(r->getDecisionNote()));
        }

        auto statusItemOwner = std::make_unique<QTableWidgetItem>(QString::fromUtf8("● %1")
            .arg(QString::fromUtf8(statusLabel(r->getStatus()).c_str())));
        auto* statusItem = statusItemOwner.get();
        statusItem->setData(Qt::UserRole, static_cast<int>(r->getStatus()));
        statusItem->setForeground(QBrush(statusColorFor(r->getStatus())));

        clientTable_->setItem(row, 0, new QTableWidgetItem(QString::number(r->getId())));
        clientTable_->setItem(row, 1, new QTableWidgetItem(QString::fromUtf8(typeLabel(r->getType()).c_str())));
        clientTable_->setItem(row, 2, new QTableWidgetItem(projTitle));
        clientTable_->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(r->getDesiredStart().toString())));
        clientTable_->setItem(row, 4, new QTableWidgetItem(QString::number(r->getHours(), 'f', 1)));
        clientTable_->setItem(row, 5, statusItemOwner.release());
        clientTable_->setItem(row, 6, new QTableWidgetItem(note));
    }
}

void RequestsPage::populateAdminTable(QTableWidget* table, const std::vector<const BookingRequest*>& items, bool) {
    const Studio& st = context_.studio();
    table->setRowCount(static_cast<int>(items.size()));

    for (int row = 0; row < static_cast<int>(items.size()); ++row) {
        const BookingRequest* r = items[static_cast<std::size_t>(row)];
        const Client* cl = st.queries().clients().find(r->getClientId());
        const QString clName = cl ? QString::fromStdString(cl->getName())
            : QString::fromUtf8("Клиент #%1").arg(r->getClientId());

        const Project* proj = r->getProjectId() != 0 ? st.queries().projects().find(r->getProjectId()) : nullptr;
        QString projTitle;
        if (proj != nullptr) projTitle = QString::fromStdString(proj->getTitle());
        else if (r->getProjectId() == 0) projTitle = QString::fromUtf8("—");
        else projTitle = QString::fromUtf8("Проект #%1").arg(r->getProjectId());

        QString extra;
        if (r->getStatus() == RequestStatus::APPROVED && r->getSessionId() != 0) {
            extra = QString::fromUtf8("Сессия #%1").arg(r->getSessionId());
        }
        else if (!r->getDecisionNote().empty()) {
            extra = QString::fromStdString(r->getDecisionNote());
        }
        else if (!r->getComment().empty()) {
            extra = QString::fromStdString(r->getComment());
        }

        auto statusItemOwner = std::make_unique<QTableWidgetItem>(QString::fromUtf8("● %1")
            .arg(QString::fromUtf8(statusLabel(r->getStatus()).c_str())));
        auto* statusItem = statusItemOwner.get();
        statusItem->setData(Qt::UserRole, static_cast<int>(r->getStatus()));
        statusItem->setForeground(QBrush(statusColorFor(r->getStatus())));

        table->setItem(row, 0, new QTableWidgetItem(QString::number(r->getId())));
        table->setItem(row, 1, new QTableWidgetItem(clName));
        table->setItem(row, 2, new QTableWidgetItem(QString::fromUtf8(typeLabel(r->getType()).c_str())));
        table->setItem(row, 3, new QTableWidgetItem(projTitle));
        table->setItem(row, 4, new QTableWidgetItem(QString::fromStdString(r->getDesiredStart().toString())));
        table->setItem(row, 5, new QTableWidgetItem(QString::number(r->getHours(), 'f', 1)));
        table->setItem(row, 6, statusItemOwner.release());
        table->setItem(row, 7, new QTableWidgetItem(extra));
    }
}

void RequestsPage::refresh() {
    const User* user = context_.auth().currentUser();
    if (!user) return;

    const Role role = user->getRole();
    const bool isAdmin = (role == Role::ADMIN);
    const bool isClient = (role == Role::CLIENT);

    newRequestBtn_->setVisible(isAdmin || isClient);
    clientView_->setVisible(isClient);
    adminView_->setVisible(isAdmin);

    if (isClient) {
        const auto items = context_.bookings().visibleRequests();
        clientTable_->setVisible(!items.empty());
        clientEmpty_->setVisible(items.empty());
        cancelBtn_->setEnabled(!items.empty());
        populateClientTable(items);
    }
    else if (isAdmin) {
        const auto pending = context_.bookings().pendingForReview();
        pendingTable_->setVisible(!pending.empty());
        pendingEmpty_->setVisible(pending.empty());
        populateAdminTable(pendingTable_, pending, true);

        const auto all = context_.bookings().visibleRequests();
        allTable_->setVisible(!all.empty());
        allEmpty_->setVisible(all.empty());
        populateAdminTable(allTable_, all, false);

        const bool hasPending = !pending.empty();
        approveBtn_->setEnabled(hasPending);
        rejectBtn_->setEnabled(hasPending);
    }
}

void RequestsPage::onNewRequestClicked() {
    BookingFormDialog dlg(context_, themeManager_, this);
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit dataChanged();
    }
}

void RequestsPage::onCancelClicked() {
    const int reqId = selectedRequestId(clientTable_);
    if (reqId == 0) {
        QMessageBox::information(this, QString::fromUtf8("Отмена заявки"),
            QString::fromUtf8("Выберите заявку в таблице."));
        return;
    }

    try {
        context_.bookings().cancel(reqId, context_.now());
        context_.save();
        refresh();
        emit dataChanged();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(this, QString::fromUtf8("Не удалось отменить заявку"), QString::fromUtf8(e.what()));
    }
}

void RequestsPage::onApproveClicked() {
    const QTableWidget* activeTable = (adminTabs_->currentIndex() == 0) ? pendingTable_ : allTable_;
    const int reqId = selectedRequestId(activeTable);
    if (reqId == 0) {
        QMessageBox::information(this, QString::fromUtf8("Одобрение заявки"),
            QString::fromUtf8("Выберите заявку в списке."));
        return;
    }

    ApproveDialog dlg(reqId, context_, themeManager_, this);
    if (dlg.exec() == QDialog::Accepted) {
        refresh();
        emit dataChanged();
    }
}

void RequestsPage::onRejectClicked() {
    const QTableWidget* activeTable = (adminTabs_->currentIndex() == 0) ? pendingTable_ : allTable_;
    const int reqId = selectedRequestId(activeTable);
    if (reqId == 0) {
        QMessageBox::information(this, QString::fromUtf8("Отклонение заявки"),
            QString::fromUtf8("Выберите заявку в списке."));
        return;
    }

    bool ok = false;
    const QString reason = QInputDialog::getText(
        this,
        QString::fromUtf8("Отклонение заявки #%1").arg(reqId),
        QString::fromUtf8("Укажите причину отклонения (до %1 символов):").arg(BookingRequest::kMaxDecisionNoteLength),
        QLineEdit::Normal,
        QString(),
        &ok);
    if (!ok) return;

    const std::string stdReason = reason.trimmed().toStdString();
    if (util::utf8Length(stdReason) > BookingRequest::kMaxDecisionNoteLength) {
        QMessageBox::warning(this, QString::fromUtf8("Ошибка ввода"),
            QString::fromUtf8("Причина отклонения не должна превышать %1 символов.")
            .arg(BookingRequest::kMaxDecisionNoteLength));
        return;
    }

    try {
        context_.bookings().reject(reqId, stdReason, context_.now());
        context_.save();
        refresh();
        emit dataChanged();
    }
    catch (const StudioException& e) {
        QMessageBox::warning(this, QString::fromUtf8("Не удалось отклонить заявку"), QString::fromUtf8(e.what()));
    }
}