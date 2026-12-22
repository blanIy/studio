#include "UiKit.h"

#include <memory>
#include <exception>

#include <QAbstractItemView>
#include <QDateEdit>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLayout>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

#include "Format.h"
#include "PageHeader.h"
#include "Icons.h"
#include "ThemeManager.h"

namespace ui {

QVBoxLayout* pageLayout(QWidget* parent, const QString& title, const QString& subtitle) {
    auto* root = new QVBoxLayout(parent);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(title, subtitle, nullptr, parent));
    return root;
}

DateRangeEditors dateRangeEditors(QWidget* parent) {
    const QDate today = QDate::currentDate();
    auto* from = new QDateEdit(QDate(today.year(), today.month(), 1), parent);
    auto* to = new QDateEdit(today, parent);
    for (QDateEdit* e : { from, to }) {
        e->setCalendarPopup(true);
        e->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    }
    return {from, to};
}

ScrollPage scrollPage(QWidget* parent) {
    auto* rootLayout = new QVBoxLayout(parent);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto* scrollArea = new QScrollArea(parent);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);

    auto* container = new QWidget(scrollArea);
    container->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    scrollArea->setWidget(container);

    auto* mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(24, 24, 24, 24);
    mainLayout->setSpacing(16);
    return {container, mainLayout};
}



ScrollPage scrollPageWithHeader(QWidget* parent, const QString& title, const QString& subtitle) {
    auto page = scrollPage(parent);
    page.layout->addWidget(new PageHeader(title, subtitle, nullptr, page.container));
    return page;
}

QScrollArea* dialogScroll(QWidget* parent) {
    auto* rootLayout = new QVBoxLayout(parent);
    rootLayout->setContentsMargins(16, 16, 16, 16);
    rootLayout->setSpacing(0);

    auto* scrollArea = new QScrollArea(parent);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    scrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    rootLayout->addWidget(scrollArea);
    return scrollArea;
}

void setProp(QWidget* w, const char* name, const QVariant& value) {
    w->setProperty(name, value);
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

void setVariant(QWidget* w, const char* variant) {
    setProp(w, "variant", QString::fromLatin1(variant));
}

QPushButton* button(const QString& text, const char* variant, QWidget* parent) {
    auto* b = new QPushButton(text, parent);
    b->setProperty("variant", QString::fromLatin1(variant));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QPushButton* iconButton(const QString& text, const QString& iconName, const char* variant, const ThemeManager& themeManager,
                        QWidget* parent) {
    QPushButton* b = button(text, variant, parent);
    const QString token = (QString::fromLatin1(variant) == QLatin1String("primary") ||
                           QString::fromLatin1(variant) == QLatin1String("danger"))
                              ? QStringLiteral("on_accent")
                              : QStringLiteral("text");
    b->setIcon(Icons::get(iconName, themeManager.color(token), 16));
    b->setIconSize(QSize(16, 16));
    QObject::connect(&themeManager, &ThemeManager::themeChanged, b, [b, iconName, token, &themeManager](ThemeMode) {
        b->setIcon(Icons::get(iconName, themeManager.color(token), 16));
    });
    return b;
}

QFrame* card(QWidget* parent) {
    auto* f = new QFrame(parent);
    f->setObjectName(QStringLiteral("CardFrame"));
    f->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    return f;
}

QLabel* label(const QString& text, const char* role, QWidget* parent) {
    auto* l = new QLabel(text, parent);
    if (role != nullptr) l->setProperty("role", QString::fromLatin1(role));
    l->setWordWrap(true);
    return l;
}

QTableWidget* table(const QStringList& headers, QWidget* parent) {
    auto* t = new QTableWidget(parent);
    t->setColumnCount(static_cast<int>(headers.size()));
    t->setHorizontalHeaderLabels(headers);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->verticalHeader()->setVisible(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    t->horizontalHeader()->setStretchLastSection(true);
    t->setWordWrap(true);
    t->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    return t;
}

QTableWidgetItem* setCell(QTableWidget* t, int row, int col, const QString& text, const QVariant& data) {
    auto itemOwner = std::make_unique<QTableWidgetItem>(text);
    auto* item = itemOwner.get();
    if (data.isValid()) item->setData(Qt::UserRole, data);
    t->setItem(row, col, itemOwner.release());
    return item;
}

QScrollArea* scroll(QWidget* content, QWidget* parent) {
    auto* area = new QScrollArea(parent);
    area->setWidgetResizable(true);
    area->setFrameShape(QFrame::NoFrame);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(content);
    return area;
}

void detachLayoutItems(QLayout* layout) {
    while (std::unique_ptr<QLayoutItem> item{layout->takeAt(0)}) {
        // Destroy the detached item, retaining the widget for reflow or deferred deletion.
    }
}

void clearLayout(QLayout* layout) {
    while (std::unique_ptr<QLayoutItem> item{layout->takeAt(0)}) {
        if (QWidget* w = item->widget()) {
            w->hide();
            w->deleteLater();
        }
        if (QLayout* child = item->layout()) {
            clearLayout(child);
            child->deleteLater();
        }

    }
}

void error(QWidget* parent, const QString& message) {
    QMessageBox::warning(parent, Format::ru("Не удалось выполнить действие"), message);
}

void info(QWidget* parent, const QString& title, const QString& message) {
    QMessageBox::information(parent, title, message);
}

bool confirm(QWidget* parent, const QString& title, const QString& message) {
    return QMessageBox::question(parent, title, message, QMessageBox::Yes | QMessageBox::No, QMessageBox::No) ==
           QMessageBox::Yes;
}

void reportException(QWidget* parent, const std::exception& error) {
    ui::error(parent, Format::qs(error.what()));
}

}  // namespace ui
