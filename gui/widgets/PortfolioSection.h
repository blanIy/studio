#pragma once
#include <vector>

#include <QWidget>

class QGridLayout;
class QResizeEvent;

// Блок «С кем мы работали» для главной страницы и страницы «О студии».
// Список артистов задан в portfolio::kArtists (gui/theme/Portfolio.h): чтобы добавить имя, достаточно новой строки там.
class PortfolioSection : public QWidget {
    Q_OBJECT
public:
    explicit PortfolioSection(QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void relayout();

    QGridLayout* grid_ = nullptr;
    std::vector<QWidget*> cards_;
};
