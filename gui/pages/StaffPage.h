#pragma once
#include "PageBase.h"

class QTabWidget;
class QTableWidget;
class AppContext;
class ThemeManager;

// «Клиенты и персонал» (администратор): клиенты, звукорежиссёры, продюсеры. Все значения редактируются здесь.
class StaffPage : public PageBase {
    Q_OBJECT
public:
    StaffPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    void refresh() override;

private:
    QWidget* buildTab(QTableWidget*& table, int columns, bool canAdd, const std::function<void()>& add, const std::function<void()>& edit,
                      const std::function<void()>& remove);
    int selectedId(const QTableWidget* table) const;
    void fillClients();
    void fillEngineers();
    void fillProducers();
    void editClient();
    void removeClient();
    void editEngineer(bool createNew);
    void removeEngineer();
    void editProducer(bool createNew);
    void removeProducer();
    void run(const std::function<void()>& action);

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* clients_ = nullptr;
    QTableWidget* engineers_ = nullptr;
    QTableWidget* producers_ = nullptr;
};
