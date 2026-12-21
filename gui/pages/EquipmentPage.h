#pragma once
#include "PageBase.h"

class QTableWidget;
class AppContext;
class ThemeManager;

// Оборудование и залы. Звукорежиссёр сообщает о поломке; администратор управляет залами, складом и ремонтом.
class EquipmentPage : public PageBase {
    Q_OBJECT
public:
    EquipmentPage(AppContext& context, ThemeManager& themeManager, bool adminMode, QWidget* parent = nullptr);
    void refresh() override;

private:
    QWidget* buildEquipmentTab();
    QWidget* buildRoomsTab();
    int selectedId(const QTableWidget* table) const;
    void reportBroken();
    void addEquipment();
    void install();
    void uninstall();
    void repair();
    void removeEquipment();
    void addRoom();
    void editRoomRates();
    void removeRoom();
    void run(const std::function<void()>& action);

    AppContext& context_;
    ThemeManager& themeManager_;
    bool adminMode_;
    QTableWidget* equipment_ = nullptr;
    QTableWidget* rooms_ = nullptr;
};
