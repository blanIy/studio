#pragma once
#include "PageBase.h"
#include <vector>

class QVBoxLayout;
class QHBoxLayout;
class RescheduleOffer;
class AppContext;

// Уведомления текущего пользователя. Для клиента с открытым предложением переноса при поломке
// карточка содержит кнопки выбора нового времени и «Вернуть деньги».
class NotificationsPage : public PageBase {
    Q_OBJECT
public:
    explicit NotificationsPage(AppContext& context, QWidget* parent = nullptr);
    void refresh() override;

private:
    void addMatchingOffers(QHBoxLayout* actions, QWidget* card, int offerId,
                           const std::vector<const RescheduleOffer*>& offers);
    void addOfferActions(QHBoxLayout* actions, QWidget* card, const RescheduleOffer& offer);
    AppContext& context_;
    QVBoxLayout* list_ = nullptr;
};
