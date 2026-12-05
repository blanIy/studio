#pragma once
#include <QWidget>
#include <vector>

class QGridLayout;
class QLabel;
class QResizeEvent;
class ThemeManager;

class ContactsPage : public QWidget {
    Q_OBJECT
public:
    explicit ContactsPage(ThemeManager& themeManager, QWidget* parent = nullptr);

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void applyThemeIcons();

private:
    void relayoutCards();

    ThemeManager& themeManager_;
    QGridLayout* grid_ = nullptr;
    std::vector<QWidget*> cards_;
    std::vector<QLabel*> iconLabels_;
    std::vector<QString> iconNames_;
};