#include "PortfolioSection.h"

#include <memory>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "Portfolio.h"

namespace {

QString sv(std::string_view v) {
    return QString::fromUtf8(v.data(), static_cast<int>(v.size()));
}

}  // namespace

PortfolioSection::PortfolioSection(QWidget* parent) : QWidget(parent) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(8);

    auto* title = new QLabel(sv(portfolio::kSectionTitle), this);
    title->setProperty("role", QStringLiteral("h2"));
    root->addWidget(title);

    auto* note = new QLabel(sv(portfolio::kSectionNote), this);
    note->setProperty("role", QStringLiteral("caption"));
    note->setWordWrap(true);
    root->addWidget(note);

    auto gridOwner = std::make_unique<QGridLayout>();
    grid_ = gridOwner.get();
    grid_->setSpacing(12);
    root->addLayout(gridOwner.release());

    for (const portfolio::Artist& a : portfolio::kArtists) {
        auto* card = new QFrame(this);
        card->setObjectName(QStringLiteral("CardFrame"));
        card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto* l = new QVBoxLayout(card);
        l->setContentsMargins(16, 14, 16, 14);
        l->setSpacing(4);
        auto* name = new QLabel(sv(a.name), card);
        name->setProperty("role", QStringLiteral("h2"));
        name->setWordWrap(true);
        l->addWidget(name);
        auto* genre = new QLabel(sv(a.genre), card);
        genre->setProperty("role", QStringLiteral("caption"));
        l->addWidget(genre);
        auto* work = new QLabel(sv(a.work), card);
        work->setWordWrap(true);
        l->addWidget(work);
        cards_.push_back(card);
    }
    relayout();
}

void PortfolioSection::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    relayout();
}

void PortfolioSection::relayout() {
    while (std::unique_ptr<QLayoutItem> item{grid_->takeAt(0)}){ /* The detached layout item is released at the end of the iteration. */ }
    int cols = 1;
    if (width() >= 900) cols = 3;
    else if (width() >= 560) cols = 2;
    for (std::size_t i = 0; i < cards_.size(); ++i) {
        const auto idx = static_cast<int>(i);
        grid_->addWidget(cards_[i], idx / cols, idx % cols);
    }
}
