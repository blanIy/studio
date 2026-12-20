#pragma once
#include "PageBase.h"

class QVBoxLayout;
class AppContext;

// Уведомления текущего пользователя. Для клиента с открытым предложением переноса при поломке
// карточка содержит кнопки выбора нового времени и «Вернуть деньги».
class NotificationsPage : public PageBase {
    Q_OBJECT
public:
    NotificationsPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    AppContext& context_;
    QVBoxLayout* list_ = nullptr;
};
