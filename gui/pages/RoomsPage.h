#pragma once
#include <QWidget>

#include "PageBase.h"
#include <vector>

class QGridLayout;
class QVBoxLayout;
class StudioRoom;
class QLabel;
class QResizeEvent;
class QTableWidget;
class QWidget;
class AppContext;
class EmptyState;
class ThemeManager;

class RoomsPage : public PageBase {
    Q_OBJECT
public:
    explicit RoomsPage(AppContext& context,
        ThemeManager& themeManager,
        QWidget* parent = nullptr);

    void refresh() override;

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void appendEquipment(QVBoxLayout* cardLayout, QWidget* card, const StudioRoom& room) const;
    void clearRoomCards();
    void relayoutRoomCards();

    AppContext& context_;
    ThemeManager& themeManager_;
    QWidget* contentContainer_ = nullptr;
    QGridLayout* roomsGrid_ = nullptr;
    std::vector<QWidget*> roomCards_;
    QLabel* rentalTitle_ = nullptr;
    QTableWidget* rentalTable_ = nullptr;
    EmptyState* emptyState_ = nullptr;
};