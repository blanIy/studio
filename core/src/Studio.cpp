#include "Studio.h"

#include <string_view>
#include <functional>
#include <format>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <numeric>

#include "Algorithms.h"
#include "EngineerRules.h"
#include "Exceptions.h"
#include "Utils.h"

namespace {

    long long dayStartMinutes(const DateTime& d) {
        return DateTime(d.year(), d.month(), d.day()).toMinutes();
    }

    std::string toLowerAscii(const std::string& s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    NotificationData makeNotificationData(NotificationType type, std::string_view title, std::string_view text,
                                          NotificationLinks links, std::string_view key) {
        NotificationData data;
        data.type = type; data.title = title; data.text = text;
        data.orderId = links.orderId; data.sessionId = links.sessionId;
        data.offerId = links.offerId; data.key = key;
        return data;
    }

}

Studio::Studio() = default;

Studio::Studio(Studio&& other)
    : clients_(std::move(other.clients_)),
      engineers_(std::move(other.engineers_)),
      producers_(std::move(other.producers_)),
      equipment_(std::move(other.equipment_)),
      rooms_(std::move(other.rooms_)),
      projects_(std::move(other.projects_)),
      sessions_(std::move(other.sessions_)),
      invoices_(std::move(other.invoices_)),
      users_(std::move(other.users_)),
      tracks_(std::move(other.tracks_)),
      requests_(std::move(other.requests_)),
      services_(std::move(other.services_)),
      orders_(std::move(other.orders_)),
      audit_(std::move(other.audit_)),
      notifications_(std::move(other.notifications_)),
      offers_(std::move(other.offers_)),
      orderItems_(std::move(other.orderItems_)),
      activityContext_(std::move(other.activityContext_)) {}

Studio& Studio::operator=(Studio&& other) {
    if (this != &other) {
        clients_ = std::move(other.clients_);
        engineers_ = std::move(other.engineers_);
        producers_ = std::move(other.producers_);
        equipment_ = std::move(other.equipment_);
        rooms_ = std::move(other.rooms_);
        projects_ = std::move(other.projects_);
        sessions_ = std::move(other.sessions_);
        invoices_ = std::move(other.invoices_);
        users_ = std::move(other.users_);
        tracks_ = std::move(other.tracks_);
        requests_ = std::move(other.requests_);
        services_ = std::move(other.services_);
        orders_ = std::move(other.orders_);
        audit_ = std::move(other.audit_);
        notifications_ = std::move(other.notifications_);
        offers_ = std::move(other.offers_);
        orderItems_ = std::move(other.orderItems_);
        activityContext_ = std::move(other.activityContext_);
    }
    return *this;
}



void Studio::logEvent(AuditCategory category, const std::string& msg) {
    activityContext_.activity_.push_back(msg);
    if (activityContext_.activity_.size() > 20) activityContext_.activity_.pop_front();
    if (activityContext_.logger_) activityContext_.logger_(msg);
    (*this).activity().audit(category, msg);
}

void StudioActivity::audit(AuditCategory category, const std::string& text) {
    AuditEntry entry(owner().audit_.nextId(), owner().activity().currentTime(), owner().activityContext_.actor_, category, text);
    owner().audit_.add(std::move(entry));
    while (owner().audit_.size() > Studio::kMaxAuditEntries) {
        const int oldest = owner().audit_.begin()->getId();
        owner().audit_ -= oldest;
    }
}

void Studio::validateUserRefsAndLogin(const User& u) const {
    const std::string lowerLogin = toLowerAscii(u.getLogin());
    if (const User* dup = users_.findIf([&lowerLogin](const User& existing) {
        return toLowerAscii(existing.getLogin()) == lowerLogin;
        });
        dup) {
        throw ConstraintViolationException("логин «" + u.getLogin() + "» уже занят");
    }
    if (u.getRole() == Role::CLIENT) {
        clients_.get(u.getLinkedPersonId());
    }
    else if (u.getRole() == Role::ENGINEER) {
        engineers_.get(u.getLinkedPersonId());
    }
}

void Studio::validateTrackRules(const Track& t) const {
    const Project& pr = projects_.get(t.getProjectId());
    users_.get(t.getUploadedByUserId());

    if (t.getVersion() == TrackVersion::MIX && pr.getStatus() < ProjectStatus::RECORDING) {
        throw ConstraintViolationException("загрузка микса возможна только начиная с этапа «запись»");
    }
    if (t.getVersion() == TrackVersion::MASTER && pr.getStatus() < ProjectStatus::MIXING) {
        throw ConstraintViolationException("загрузка мастера возможна только начиная с этапа «сведение»");
    }

    const std::string lowerTitle = util::toLowerUtf8(t.getTitle());
    const Track* dup = tracks_.findIf([&t, &lowerTitle](const Track& existing) {
        return existing.getProjectId() == t.getProjectId() &&
            existing.getVersion() == t.getVersion() &&
            util::toLowerUtf8(existing.getTitle()) == lowerTitle;
        });
    if (dup) {
        throw ConstraintViolationException(std::format("в проекте #{} уже есть трек «{}» версии {}", std::to_string(t.getProjectId()), t.getTitle(), versionLabel(t.getVersion())));
    }
}

int StudioPeople::registerClient(Client c) {
    c.setId(owner().clients_.nextId());
    const int id = c.getId();
    const std::string name = c.getName();
    owner().clients_.add(std::move(c));
    owner().logEvent(AuditCategory::PEOPLE, std::format("Зарегистрирован клиент #{} {}", std::to_string(id), name));
    return id;
}

int StudioPeople::registerEngineer(SoundEngineer e) {
    e.setId(owner().engineers_.nextId());
    const int id = e.getId();
    const std::string name = e.getName();
    owner().engineers_.add(std::move(e));
    owner().logEvent(AuditCategory::PEOPLE, std::format("Принят звукорежиссёр #{} {}", std::to_string(id), name));
    return id;
}

int StudioPeople::registerProducer(Producer p) {
    p.setId(owner().producers_.nextId());
    const int id = p.getId();
    const std::string name = p.getName();
    owner().producers_.add(std::move(p));
    owner().logEvent(AuditCategory::PEOPLE, std::format("Добавлен продюсер #{} {}", std::to_string(id), name));
    return id;
}

int StudioPeople::registerEquipment(Equipment e) {
    e.setId(owner().equipment_.nextId());
    const int id = e.getId();
    const std::string model = e.getModel();
    owner().equipment_.add(std::move(e));
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Добавлено оборудование #{} {}", std::to_string(id), model));
    return id;
}

int StudioPeople::registerRoom(StudioRoom r) {
    r.setId(owner().rooms_.nextId());
    const int id = r.getId();
    const std::string name = r.getName();
    owner().rooms_.add(std::move(r));
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Добавлен зал #{} {}", std::to_string(id), name));
    return id;
}

int StudioPeople::createProject(Project p) {
    owner().clients_.get(p.getClientId());
    p.setId(owner().projects_.nextId());
    const int id = p.getId();
    const std::string title = p.getTitle();
    owner().projects_.add(std::move(p));
    owner().logEvent(AuditCategory::PROJECTS, std::format("Создан проект #{} «{}»", std::to_string(id), title));
    return id;
}

int StudioPeople::registerUser(User u) {
    owner().validateUserRefsAndLogin(u);
    u.setId(owner().users_.nextId());
    const int id = u.getId();
    const std::string login = u.getLogin();
    const std::string roleName = roleLabel(u.getRole());
    owner().users_.add(std::move(u));
    owner().logEvent(AuditCategory::ACCOUNT, std::format("Создана учётная запись #{} ({}, {})", std::to_string(id), login, roleName));
    return id;
}

int StudioPeople::addTrack(Track t) {
    owner().validateTrackRules(t);
    t.setId(owner().tracks_.nextId());
    const int id = t.getId();
    const std::string title = t.getTitle();
    const int projectId = t.getProjectId();
    owner().tracks_.add(std::move(t));
    owner().logEvent(AuditCategory::PROJECTS, std::format("Добавлен трек #{} «{}» в проект #{}", std::to_string(id), title, std::to_string(projectId)));
    return id;
}

void StudioPeople::setClientDiscount(int clientId, double percent) {
    owner().clients_.get(clientId).setDiscountPercent(percent);
    owner().logEvent(AuditCategory::PEOPLE, std::format("Клиенту #{} установлена скидка {}%", std::to_string(clientId), util::num(percent)));
}

void StudioPeople::removeClient(int id) {
    owner().clients_.get(id);
    if (owner().projects_.findIf([id](const Project& p) { return p.getClientId() == id; }) ||
        owner().sessions_.findIf([id](const std::unique_ptr<Session>& s) { return s->clientId() == id; }))
        throw ConstraintViolationException(std::format("клиент #{} связан с проектами или сессиями", std::to_string(id)));
    if (owner().requests_.findIf([id](const BookingRequest& r) { return r.getClientId() == id; }))
        throw ConstraintViolationException(std::format("клиент #{} связан с заявками на бронирование", std::to_string(id)));
    if (owner().users_.findIf([id](const User& u) { return u.getRole() == Role::CLIENT && u.getLinkedPersonId() == id; }))
        throw ConstraintViolationException(std::format("клиент #{} связан с учётной записью", std::to_string(id)));
    if (owner().orders_.findIf([id](const Order& o) { return o.getClientId() == id; }))
        throw ConstraintViolationException(std::format("клиент #{} связан с заказами", std::to_string(id)));
    owner().clients_ -= id;
    owner().logEvent(AuditCategory::PEOPLE, std::format("Удалён клиент #{}", std::to_string(id)));
}

void StudioPeople::removeEngineer(int id) {
    owner().engineers_.get(id);
    if (owner().sessions_.findIf([id](const std::unique_ptr<Session>& s) { return s->engineerId() == id; }))
        throw ConstraintViolationException(std::format("звукорежиссёр #{} назначен на сессии", std::to_string(id)));
    if (owner().requests_.findIf([id](const BookingRequest& r) { return r.getPreferredEngineerId() == id; }))
        throw ConstraintViolationException(std::format("звукорежиссёр #{} указан в заявках на бронирование", std::to_string(id)));
    if (owner().users_.findIf([id](const User& u) { return u.getRole() == Role::ENGINEER && u.getLinkedPersonId() == id; }))
        throw ConstraintViolationException(std::format("звукорежиссёр #{} связан с учётной записью", std::to_string(id)));
    if (owner().orderItems_.findIf([id](const OrderItem& i) {
            return i.data().engineerId == id || i.data().requestedEngineerId == id; }))
        throw ConstraintViolationException(std::format("звукорежиссёр #{} указан в заказах", std::to_string(id)));
    owner().engineers_ -= id;
    owner().logEvent(AuditCategory::PEOPLE, std::format("Удалён звукорежиссёр #{}", std::to_string(id)));
}

void StudioPeople::removeProducer(int id) {
    owner().producers_.get(id);
    if (owner().sessions_.findIf([id](const std::unique_ptr<Session>& s) { return s->producerId() == id; }))
        throw ConstraintViolationException(std::format("продюсер #{} назначен на сессии", std::to_string(id)));
    owner().producers_ -= id;
    owner().logEvent(AuditCategory::PEOPLE, std::format("Удалён продюсер #{}", std::to_string(id)));
}

void StudioPeople::removeRoom(int id) {
    const StudioRoom& room = owner().rooms_.get(id);
    if (owner().sessions_.findIf([id](const std::unique_ptr<Session>& s) { return s->roomId() == id; }))
        throw ConstraintViolationException(std::format("зал #{} используется в сессиях", std::to_string(id)));
    if (owner().requests_.findIf([id](const BookingRequest& r) { return r.getPreferredRoomId() == id; }))
        throw ConstraintViolationException(std::format("зал #{} указан в заявках на бронирование", std::to_string(id)));
    if (owner().services_.findIf([id](const std::unique_ptr<Service>& s) {
            const auto& list = s->tariffs();
            return std::ranges::any_of(list, [id](const Tariff& t) { return t.slotRoomId == id; });
        }))
        throw ConstraintViolationException(std::format("зал #{} указан в тарифах услуг", std::to_string(id)));
    if (!room.equipmentIds().empty())
        throw ConstraintViolationException(std::format("сначала снимите оборудование из зала #{}", std::to_string(id)));
    const std::string name = room.getName();
    owner().rooms_ -= id;
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Удалён зал #{} {}", std::to_string(id), name));
}

int StudioSchedule::roomOfEquipment(int equipmentId) const {
    const auto* r = owner().rooms_.findIf([equipmentId](const StudioRoom& room) { return room.hasEquipment(equipmentId); });
    return r ? r->getId() : 0;
}

void StudioPeople::removeEquipment(int id) {
    owner().equipment_.get(id);
    if (owner().schedule().roomOfEquipment(id) != 0) throw ConstraintViolationException(std::format("сначала снимите оборудование #{} из зала", std::to_string(id)));
    owner().equipment_ -= id;
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Удалено оборудование #{}", std::to_string(id)));
}

void StudioPeople::removeProject(int id) {
    owner().projects_.get(id);
    if (owner().sessions_.findIf([id](const std::unique_ptr<Session>& s) { return s->projectId() == id; }))
        throw ConstraintViolationException(std::format("проект #{} используется в сессиях", std::to_string(id)));
    if (owner().requests_.findIf([id](const BookingRequest& r) { return r.getProjectId() == id; }))
        throw ConstraintViolationException(std::format("проект #{} используется в заявках на бронирование", std::to_string(id)));
    if (owner().tracks_.findIf([id](const Track& t) { return t.getProjectId() == id; }))
        throw ConstraintViolationException(std::format("у проекта #{} есть загруженные треки", std::to_string(id)));
    if (owner().orderItems_.findIf([id](const OrderItem& i) { return i.data().projectId == id; }))
        throw ConstraintViolationException(std::format("проект #{} используется в заказах", std::to_string(id)));
    owner().projects_ -= id;
    owner().logEvent(AuditCategory::PROJECTS, std::format("Удалён проект #{}", std::to_string(id)));
}

void StudioPeople::removeTrack(int id) {
    owner().tracks_.get(id);
    owner().tracks_ -= id;
    owner().logEvent(AuditCategory::PROJECTS, std::format("Удалён трек #{}", std::to_string(id)));
}

int StudioCatalog::addService(std::unique_ptr<Service> s) {
    if (!s) throw ValidationException("услуга не задана");
    if (owner().catalog().serviceNameTaken(s->getName())) throw ValidationException("услуга с таким названием уже есть");
    owner().catalog().checkTariffRooms(*s);
    s->setId(owner().services_.nextId());
    const int id = s->getId();
    const std::string name = s->getName();
    owner().services_.add(std::move(s));
    owner().logEvent(AuditCategory::CATALOG, std::format("Добавлена услуга #{} «{}»", std::to_string(id), name));
    return id;
}

void StudioCatalog::removeService(int id) {
    owner().services_.get(id);
    if (owner().orderOps().serviceHasOrders(id))
        throw ConstraintViolationException(std::format("по услуге #{} есть заказы: её можно только отключить", std::to_string(id)));
    owner().services_ -= id;
    owner().logEvent(AuditCategory::CATALOG, std::format("Удалена услуга #{}", std::to_string(id)));
}

bool StudioCatalog::serviceNameTaken(const std::string& name, int exceptId) const {
    const std::string lower = util::toLowerUtf8(util::trim(name));
    return std::ranges::any_of(owner().services_, [&exceptId, &lower](const std::unique_ptr<Service>& s) {
        return s->getId() != exceptId && util::toLowerUtf8(s->getName()) == lower;
    });
}

void StudioCatalog::checkTariffRoom(const Tariff& t) const {
    if (t.slotRoomId != 0) owner().rooms_.get(t.slotRoomId);
}

void StudioCatalog::checkTariffRooms(const Service& s) const {
    for (const Tariff& t : s.tariffs()) owner().catalog().checkTariffRoom(t);
}

PricingContext StudioCatalog::pricingContext(int clientId, int roomId, int producerId) const {
    PricingContext ctx;
    if (roomId != 0) {
        const StudioRoom& room = owner().rooms_.get(roomId);
        ctx.roomRecordingRate = room.getRecordingRatePerHour();
        ctx.roomRentalRate = room.getRentalRatePerHour();
    }
    if (producerId != 0) ctx.producerRate = owner().producers_.get(producerId).hourlyCost();
    if (clientId != 0) ctx.discountPercent = owner().clients_.get(clientId).getDiscountPercent();
    return ctx;
}

PricingContext StudioCatalog::pricingContext(int clientId, const ServiceParams& params) const {
    PricingContext ctx = owner().catalog().pricingContext(clientId, params.roomId, params.producerId);
    for (int eqId : params.rentedEquipmentIds) ctx.equipmentRentalSum += owner().equipment_.get(eqId).getRentalFee();
    return ctx;
}

void StudioCatalog::validateCatalog() const {
    for (const auto& s : owner().services_)
        if (s->isActive() && !s->isComplete())
            throw ValidationException("активная услуга «" + s->getName() + "» не имеет тарифов");
}

int StudioOrders::addOrder(Order o) {
    owner().clients_.get(o.getClientId());
    if (o.getStatus() == OrderStatus::OPEN && owner().orderOps().openOrderIdOf(o.getClientId()) != 0)
        throw ConstraintViolationException("у клиента уже есть открытый заказ");
    o.setId(owner().orders_.nextId());
    const int id = o.getId();
    owner().orders_.add(std::move(o));
    return id;
}

void StudioOrders::removeOrder(int id) {
    owner().orders_.get(id);
    if (owner().orderItems_.findIf([id](const OrderItem& i) { return i.getOrderId() == id; }))
        throw ConstraintViolationException(std::format("в заказе #{} есть позиции", std::to_string(id)));
    owner().orders_ -= id;
}

int StudioOrders::addOrderItem(OrderItem item) {
    if (const Order& order = owner().orders_.get(item.getOrderId()); order.getClientId() != item.getClientId())
        throw ConstraintViolationException("позиция и заказ принадлежат разным клиентам");
    owner().services_.get(item.data().serviceId);
    item.setId(owner().orderItems_.nextId());
    const int id = item.getId();
    owner().orderItems_.add(std::move(item));
    return id;
}

void StudioOrders::removeOrderItem(int id) {
    owner().orderItems_.get(id);
    owner().orderItems_ -= id;
}

OrderItem& StudioOrders::orderItemMutable(int id) {
    return owner().orderItems_.get(id);
}

int StudioOrders::openOrderIdOf(int clientId) const {
    const Order* o = owner().orders_.findIf([clientId](const Order& x) {
        return x.getClientId() == clientId && x.getStatus() == OrderStatus::OPEN;
    });
    return o ? o->getId() : 0;
}

std::vector<const OrderItem*> StudioOrders::itemsOfOrder(int orderId) const {
    std::vector<const OrderItem*> v;
    for (const auto& i : owner().orderItems_)
        if (i.getOrderId() == orderId) v.push_back(&i);
    mergeSort(v, [](const OrderItem* a, const OrderItem* b) { return a->getId() < b->getId(); });
    return v;
}

std::vector<const OrderItem*> StudioOrders::itemsOfClient(int clientId) const {
    std::vector<const OrderItem*> v;
    for (const auto& i : owner().orderItems_)
        if (i.getClientId() == clientId) v.push_back(&i);
    mergeSort(v, [](const OrderItem* a, const OrderItem* b) {
        if (a->data().createdAt != b->data().createdAt) return a->data().createdAt > b->data().createdAt;
        return a->getId() > b->getId();
    });
    return v;
}

bool StudioOrders::serviceHasOrders(int serviceId) const {
    return owner().orderItems_.findIf([serviceId](const OrderItem& i) { return i.data().serviceId == serviceId; }) != nullptr;
}

bool StudioOrders::tariffInUse(int serviceId, int tariffId) const {
    return owner().orderItems_.findIf([&serviceId, &tariffId](const OrderItem& i) {
               return i.data().serviceId == serviceId && i.data().params.tariffId == tariffId;
           }) != nullptr;
}

bool StudioSchedule::slotIsFree(int roomId, int clientId, const DateTime& start, double hours) const {
    owner().rooms_.get(roomId);
    const long long a = start.toMinutes();
    return !owner().isRoomOrClientBusy(roomId, clientId, a, a + std::llround(hours * 60.0), 0);
}

bool StudioSchedule::roomIsUsable(int roomId) const {
    owner().rooms_.get(roomId);
    return !owner().roomHasBrokenCriticalEquipment(roomId);
}

void StudioOrders::discardRequest(int requestId) {
    if (const BookingRequest& req = owner().requests_.get(requestId); req.getStatus() == RequestStatus::APPROVED) {
        const int sessionId = req.getSessionId();
        owner().sessions_.get(sessionId);
        if (owner().invoices_.findIf([sessionId](const Invoice& inv) { return inv.getSessionId() == sessionId; }))
            throw ConstraintViolationException(std::format("по сессии #{} уже выставлен счёт", std::to_string(sessionId)));
        owner().sessions_ -= sessionId;
    }
    owner().requests_ -= requestId;
}

std::vector<int> StudioActivity::notifyUser(int userId, NotificationData data) {
    data.userId = userId;
    if (data.createdAt == DateTime()) data.createdAt = owner().activity().currentTime();
    if (!data.key.empty() &&
        owner().notifications_.findIf([&userId, &data](const Notification& n) { return n.getUserId() == userId && n.data().key == data.key; }))
        return {};
    data.id = owner().notifications_.nextId();
    const int id = data.id;
    owner().notifications_.add(Notification(std::move(data)));
    while (owner().notifications_.size() > Studio::kMaxNotifications) owner().notifications_ -= owner().notifications_.begin()->getId();
    return {id};
}

std::vector<int> StudioActivity::notifyClient(int clientId, NotificationType type, std::string_view title,
                                      std::string_view text, NotificationLinks links,
                                      std::string_view key) {
    std::vector<int> ids;
    for (const auto& u : owner().users_) {
        if (u.getRole() != Role::CLIENT || u.getLinkedPersonId() != clientId) continue;
        auto d = makeNotificationData(type, title, text, links, key);
        for (int id : owner().activity().notifyUser(u.getId(), std::move(d))) ids.push_back(id);
    }
    return ids;
}

std::vector<int> StudioActivity::notifyEngineer(int engineerId, NotificationType type, std::string_view title,
                                        std::string_view text, NotificationLinks links,
                                        std::string_view key) {
    std::vector<int> ids;
    for (const auto& u : owner().users_) {
        if (u.getRole() != Role::ENGINEER || u.getLinkedPersonId() != engineerId) continue;
        auto d = makeNotificationData(type, title, text, links, key);
        for (int id : owner().activity().notifyUser(u.getId(), std::move(d))) ids.push_back(id);
    }
    return ids;
}

std::vector<int> StudioActivity::notifyAdmins(NotificationType type, std::string_view title, std::string_view text,
                                      NotificationLinks links, std::string_view key) {
    std::vector<int> ids;
    for (const auto& u : owner().users_) {
        if (u.getRole() != Role::ADMIN) continue;
        auto d = makeNotificationData(type, title, text, links, key);
        for (int id : owner().activity().notifyUser(u.getId(), std::move(d))) ids.push_back(id);
    }
    return ids;
}

void StudioActivity::removeNotification(int id) {
    owner().notifications_.get(id);
    owner().notifications_ -= id;
}

int StudioActivity::addOffer(RescheduleOffer offer) {
    owner().sessions_.get(offer.data().sessionId);
    owner().clients_.get(offer.data().clientId);
    for (const OfferOption& o : offer.data().options) owner().rooms_.get(o.roomId);
    offer.setId(owner().offers_.nextId());
    const int id = offer.getId();
    owner().offers_.add(std::move(offer));
    return id;
}

void StudioActivity::removeOffer(int id) {
    owner().offers_.get(id);
    owner().offers_ -= id;
}

void StudioPeople::installEquipment(int roomId, int equipmentId) {
    StudioRoom& room = owner().rooms_.get(roomId);
    const Equipment& eq = owner().equipment_.get(equipmentId);
    if (const int other = owner().schedule().roomOfEquipment(equipmentId); other != 0)
        throw ConstraintViolationException(std::format("оборудование #{} уже установлено в зале #{}", std::to_string(equipmentId), std::to_string(other)));
    room += eq;
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Оборудование #{} установлено в зал #{}", std::to_string(equipmentId), std::to_string(roomId)));
}

void StudioPeople::uninstallEquipment(int roomId, int equipmentId) {
    StudioRoom& room = owner().rooms_.get(roomId);
    room -= owner().equipment_.get(equipmentId);
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Оборудование #{} снято из зала #{}", std::to_string(equipmentId), std::to_string(roomId)));
}

void StudioPeople::reportBroken(int equipmentId) {
    owner().equipment_.get(equipmentId).markForRepair();
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Оборудование #{} отправлено в ремонт", std::to_string(equipmentId)));
}

void StudioPeople::repairEquipment(int equipmentId) {
    owner().equipment_.get(equipmentId).markRepaired();
    owner().logEvent(AuditCategory::EQUIPMENT, std::format("Оборудование #{} исправно", std::to_string(equipmentId)));
}

void StudioPeople::advanceProject(int projectId, ProjectStatus next) {
    owner().projects_.get(projectId).updateStatus(next);
    owner().logEvent(AuditCategory::PROJECTS, std::format("Проект #{} переведён на этап «{}»", std::to_string(projectId), statusLabel(next)));
}

void Studio::validateSessionRefs(const Session& s) const {
    const Client& client = clients_.get(s.clientId());
    if (s.engineerId() != 0) engineers_.get(s.engineerId());
    const StudioRoom& room = rooms_.get(s.roomId());
    if (s.projectId() != 0) {
        const Project& pr = projects_.get(s.projectId());
        if (pr.getClientId() != client.getId())
            throw ConstraintViolationException(std::format("проект #{} принадлежит другому клиенту", std::to_string(pr.getId())));
    }
    if (s.producerId() != 0) producers_.get(s.producerId());
    for (int eqId : s.rentedEquipmentIds()) {
        equipment_.get(eqId);
        if (!room.hasEquipment(eqId))
            throw ConstraintViolationException(std::format("арендуемое оборудование #{} не установлено в зале", std::to_string(eqId)));
    }
}

void Studio::validateRequestRefs(const BookingRequest& r) const {
    const Client& client = clients_.get(r.getClientId());
    if (r.getProjectId() != 0) {
        const Project& pr = projects_.get(r.getProjectId());
        if (pr.getClientId() != client.getId()) {
            throw ConstraintViolationException(std::format("проект #{} принадлежит другому клиенту", std::to_string(pr.getId())));
        }
    }
    if (r.getPreferredRoomId() != 0) {
        rooms_.get(r.getPreferredRoomId());
    }
    if (r.getPreferredEngineerId() != 0) {
        engineers_.get(r.getPreferredEngineerId());
    }
}

void Studio::checkWorkingInterval(const DateTime& start, double durationHours) const {
    const long long startMin = start.minuteOfDay();
    const long long dur = std::llround(durationHours * 60.0);
    if (startMin < kOpenHour * 60 || startMin + dur > kCloseHour * 60)
        throw ConstraintViolationException("студия работает с 08:00 до 24:00, сессия должна завершиться в тот же день");
}

void Studio::checkWorkingHours(const Session& s) const {
    checkWorkingInterval(s.start(), s.durationHours());
}

void Studio::checkAvailability(const Session& s) const {
    for (const auto& other : sessions_) {
        if (other->getId() == s.getId() || other->status() != SessionStatus::CONFIRMED || !s.overlaps(*other)) continue;
        const std::string where = std::format(" (сессия #{}, {})", std::to_string(other->getId()), other->start().toString());
        if (other->roomId() == s.roomId()) throw ScheduleConflictException(std::format("зал #{} занят{}", std::to_string(s.roomId()), where));
        if (s.engineerId() != 0 && other->engineerId() == s.engineerId()) throw ScheduleConflictException(std::format("звукорежиссёр #{} занят{}", std::to_string(s.engineerId()), where));
        if (other->clientId() == s.clientId()) throw ScheduleConflictException(std::format("клиент #{} уже участвует в другой сессии{}", std::to_string(s.clientId()), where));
        if (s.producerId() != 0 && other->producerId() == s.producerId())
            throw ScheduleConflictException(std::format("продюсер #{} занят{}", std::to_string(s.producerId()), where));
    }
}

bool Studio::isSlotBusy(int roomId, int engineerId, int clientId, const DateTime& start, double hours) const {
    const long long sMin = start.toMinutes();
    const long long eMin = sMin + std::llround(hours * 60.0);
    return std::ranges::any_of(sessions_, [roomId, engineerId, clientId, sMin, eMin](const auto& other) {
        if (other->status() != SessionStatus::CONFIRMED) return false;
        if (const bool sameResource =
            other->roomId() == roomId ||
            (engineerId != 0 && other->engineerId() == engineerId) ||
            other->clientId() == clientId;
            !sameResource) return false;
        return other->start().toMinutes() < eMin && sMin < other->end().toMinutes();
    });
}

bool Studio::roomHasBrokenCriticalEquipment(int roomId) const {
    const StudioRoom& room = rooms_.get(roomId);
    return std::ranges::any_of(room.equipmentIds(), [this](int eqId) {
        const Equipment& eq = equipment_.get(eqId);
        return !eq.isWorking() && eq.isCritical();
    });
}

std::string engineerBlockLabel(EngineerBlock b) {
    switch (b) {
        using enum EngineerBlock;
    case NONE: return "";
    case NO_SKILL: return "у звукорежиссёра нет нужного умения";
    case BUSY: return "звукорежиссёр занят в это время";
    case BREAK_TOO_SHORT: return "между сессиями звукорежиссёра должен быть перерыв не меньше 30 минут";
    case DAY_HOURS_LIMIT: return "за день звукорежиссёр работает не более 8 часов";
    case DAY_SESSIONS_LIMIT: return "за день звукорежиссёр ведёт не более 5 сессий";
    }
    return "?";
}

std::vector<TimeSpan> Studio::engineerDaySpans(int engineerId, const DateTime& day, int ignoreSessionId) const {
    std::vector<TimeSpan> spans;
    const long long dayStart = dayStartMinutes(day);
    for (const auto& s : sessions_) {
        if (s->getId() == ignoreSessionId || s->status() != SessionStatus::CONFIRMED || s->engineerId() != engineerId)
            continue;
        if (dayStartMinutes(s->start()) != dayStart) continue;
        spans.push_back({s->start().toMinutes(), s->end().toMinutes()});
    }
    return spans;
}

EngineerDayLoad StudioSchedule::engineerDayLoad(int engineerId, const DateTime& day, int ignoreSessionId) const {
    const DayStats stats = dayStats(owner().engineerDaySpans(engineerId, day, ignoreSessionId));
    EngineerDayLoad load;
    load.sessions = stats.sessions;
    load.minutes = stats.minutes;
    load.firstStartMin = stats.first;
    load.lastEndMin = stats.last;
    return load;
}

EngineerBlock StudioSchedule::engineerBlock(int engineerId, std::optional<Skill> skill, const DateTime& start, double hours,
                                    int ignoreSessionId) const {
    if (engineerId == 0) return EngineerBlock::NONE;  // сессия без звукорежиссёра (аренда)
    if (const SoundEngineer& eng = owner().engineers_.get(engineerId); skill && !eng.hasSkill(*skill)) return EngineerBlock::NO_SKILL;
    const long long a = start.toMinutes();
    return checkEngineerDay(owner().engineerDaySpans(engineerId, start, ignoreSessionId), a, a + std::llround(hours * 60.0));
}

void Studio::checkEngineerRules(const Session& s) const {
    if (s.engineerId() == 0) return;
    const EngineerBlock block =
        (*this).schedule().engineerBlock(s.engineerId(), requiredSkill(s.type()), s.start(), s.durationHours(), s.getId());
    if (block == EngineerBlock::NONE) return;
    const std::string msg = std::format("звукорежиссёр #{}: {}", std::to_string(s.engineerId()), engineerBlockLabel(block));
    if (block == EngineerBlock::BUSY) throw ScheduleConflictException(msg);
    throw ConstraintViolationException(msg);
}

std::optional<int> StudioSchedule::pickEngineer(Skill skill, const DateTime& start, double hours, int ignoreSessionId) const {
    const long long a = start.toMinutes();
    const long long b = a + std::llround(hours * 60.0);
    std::optional<Candidate> best;
    for (const auto& e : owner().engineers_) {
        if (!owner().schedule().canTakeSession(e.getId(), skill, start, hours, ignoreSessionId)) continue;
        const std::vector<TimeSpan> spans = owner().engineerDaySpans(e.getId(), start, ignoreSessionId);
        const Candidate c{e.getId(), presenceIncrease(spans, a, b), dayStats(spans).minutes};
        if (!best || isBetterCandidate(c, *best)) best = c;
    }
    if (!best) return std::nullopt;
    return best->id;
}

int StudioSchedule::planSession(SessionType type, SessionData data, int param) {
    data.id = owner().sessions_.nextId();
    data.status = SessionStatus::PLANNED;
    auto session = makeSession(type, std::move(data), param);
    owner().validateSessionRefs(*session);
    owner().checkWorkingHours(*session);

    if (requiresProject(type) && session->projectId() == 0)
        throw ConstraintViolationException("для сессии типа «" + session->typeName() + "» необходимо указать проект");
    if (session->projectId() != 0) {
        const ProjectStatus st = owner().projects_.get(session->projectId()).getStatus();
        if (type == SessionType::MIXING && st < ProjectStatus::RECORDING)
            throw ConstraintViolationException("сведение возможно только после этапа записи");
        if (type == SessionType::MASTERING && st < ProjectStatus::MIXING)
            throw ConstraintViolationException("мастеринг возможен только после этапа сведения");
    }
    const int id = session->getId();
    const std::string label = session->typeName();
    owner().sessions_.add(std::move(session));
    owner().logEvent(AuditCategory::SESSIONS, std::format("Запланирована сессия #{} ({})", std::to_string(id), label));
    return id;
}

void StudioSchedule::confirmSession(int sessionId) {
    Session& s = *owner().sessions_.get(sessionId);
    if (s.status() != SessionStatus::PLANNED)
        throw InvalidStatusTransitionException(statusLabel(s.status()), statusLabel(SessionStatus::CONFIRMED));
    owner().checkAvailability(s);
    owner().checkEngineerRules(s);
    const StudioRoom& room = owner().rooms_.get(s.roomId());
    for (int eqId : room.equipmentIds()) {
        const Equipment& eq = owner().equipment_.get(eqId);
        if (!eq.isWorking() && eq.isCritical())
            throw EquipmentUnavailableException(std::format("критичное оборудование #{} ({}) неисправно", std::to_string(eqId), eq.getModel()));
    }
    for (int eqId : s.rentedEquipmentIds()) {
        const Equipment& eq = owner().equipment_.get(eqId);
        if (!eq.isWorking()) throw EquipmentUnavailableException(std::format("арендуемое оборудование #{} ({}) неисправно", std::to_string(eqId), eq.getModel()));
    }
    s.confirm();
    owner().logEvent(AuditCategory::SESSIONS, std::format("Подтверждена сессия #{}", std::to_string(sessionId)));
}

void StudioSchedule::cancelSession(int sessionId) {
    owner().sessions_.get(sessionId)->cancel();
    owner().logEvent(AuditCategory::SESSIONS, std::format("Отменена сессия #{}", std::to_string(sessionId)));
}

void StudioSchedule::removePlannedSession(int sessionId) {
    if (const Session& s = *owner().sessions_.get(sessionId); s.status() != SessionStatus::PLANNED) {
        throw InvalidStatusTransitionException(statusLabel(s.status()), "удаление запланированной сессии");
    }
    if (owner().invoices_.findIf([sessionId](const Invoice& inv) { return inv.getSessionId() == sessionId; })) {
        throw ConstraintViolationException(std::format("по сессии #{} уже выставлен счёт", std::to_string(sessionId)));
    }
    if (owner().requests_.findIf([sessionId](const BookingRequest& r) { return r.getSessionId() == sessionId; })) {
        throw ConstraintViolationException(std::format("сессия #{} связана с заявкой на бронирование", std::to_string(sessionId)));
    }
    owner().sessions_ -= sessionId;
    owner().logEvent(AuditCategory::SESSIONS, std::format("Удалена незавершённая запланированная сессия #{}", std::to_string(sessionId)));
}

CostContext Studio::makeCostContext(int roomId, int clientId, int producerId,
                                    const std::vector<int>& rentedEquipmentIds, double trackPrice) const {
    const StudioRoom& room = rooms_.get(roomId);
    CostContext ctx;
    ctx.roomRecordingRate = room.getRecordingRatePerHour();
    ctx.roomRentalRate = room.getRentalRatePerHour();
    ctx.producerRate = producerId != 0 ? producers_.get(producerId).hourlyCost() : 0.0;
    ctx.trackPrice = trackPrice > 0.0 ? trackPrice : kDefaultTrackPrice;
    ctx.discountPercent = clientId != 0 ? clients_.get(clientId).getDiscountPercent() : 0.0;
    for (int eqId : rentedEquipmentIds) ctx.rentalSum += equipment_.get(eqId).getRentalFee();
    return ctx;
}

double StudioSchedule::calculateSessionCost(int sessionId) const {
    const Session& s = *owner().sessions_.get(sessionId);
    return s.calculateCost(owner().makeCostContext(s.roomId(), s.clientId(), s.producerId(), s.rentedEquipmentIds(), 0.0));
}

double StudioSchedule::estimateCost(SessionType type, int typeParam, double hours, CostParticipants participants, const std::vector<int>& rentedEquipmentIds, double trackPrice) const {
    const StudioRoom& room = owner().rooms_.get(participants.roomId);
    if (participants.engineerId != 0) owner().engineers_.get(participants.engineerId);
    for (int eqId : rentedEquipmentIds) {
        owner().equipment_.get(eqId);
        if (!room.hasEquipment(eqId)) {
            throw ConstraintViolationException(std::format("арендуемое оборудование #{} не установлено в зале", std::to_string(eqId)));
        }
    }

    SessionData dummy;
    dummy.id = 0;
    dummy.clientId = participants.clientId != 0 ? participants.clientId : 1;
    dummy.engineerId = participants.engineerId;
    dummy.roomId = participants.roomId;
    dummy.projectId = 0;
    dummy.producerId = participants.producerId;
    dummy.start = DateTime(2026, 1, 1, Studio::kOpenHour, 0);
    dummy.durationHours = hours;
    dummy.rentedEquipmentIds = rentedEquipmentIds;
    dummy.status = SessionStatus::PLANNED;

    const auto tempSession = makeSession(type, std::move(dummy), typeParam);
    return tempSession->calculateCost(owner().makeCostContext(participants.roomId, participants.clientId, participants.producerId, rentedEquipmentIds, trackPrice));
}

int StudioSchedule::issueInvoice(int sessionId) {
    const Session& s = *owner().sessions_.get(sessionId);
    if (s.status() != SessionStatus::CONFIRMED)
        throw ConstraintViolationException("счёт выставляется только для подтверждённой сессии");
    if (owner().invoices_.findIf([sessionId](const Invoice& i) { return i.getSessionId() == sessionId; }))
        throw ConstraintViolationException(std::format("для сессии #{} счёт уже выставлен", std::to_string(sessionId)));
    Invoice inv(owner().invoices_.nextId(), sessionId, s.clientId(), owner().schedule().calculateSessionCost(sessionId));
    const int id = inv.getId();
    const double amount = inv.getAmount();
    owner().invoices_.add(std::move(inv));
    owner().logEvent(AuditCategory::PAYMENT, std::format("Выставлен счёт #{} на {}", std::to_string(id), util::formatMoney(amount)));
    return id;
}

void StudioSchedule::payInvoice(int invoiceId, const DateTime& when) {
    owner().invoices_.get(invoiceId).processPayment(when);
    owner().logEvent(AuditCategory::PAYMENT, std::format("Оплачен счёт #{}", std::to_string(invoiceId)));
}

bool Studio::isRoomOrClientBusy(int roomId, int clientId, long long startMin, long long endMin,
                                int ignoreSessionId) const {
    return std::ranges::any_of(sessions_, [roomId, clientId, startMin, endMin, ignoreSessionId](const auto& s) {
        if (s->getId() == ignoreSessionId || s->status() != SessionStatus::CONFIRMED) return false;
        if (!(s->start().toMinutes() < endMin && startMin < s->end().toMinutes())) return false;
        return s->roomId() == roomId || (clientId != 0 && s->clientId() == clientId);
    });
}

std::vector<DateTime> StudioSchedule::freeSlots(int roomId, int engineerId, const DateTime& day, double hours,
                                        const SlotOptions& opt) const {
    owner().rooms_.get(roomId);
    if (engineerId != 0) owner().engineers_.get(engineerId);
    if (hours < Session::kMinHours || hours > Session::kMaxHours)
        throw ValidationException("длительность должна быть от 0.5 до 12 часов");
    const long long dayStart = dayStartMinutes(day);
    const long long dur = std::llround(hours * 60.0);
    std::vector<DateTime> result;
    for (long long m = Studio::kOpenHour * 60; m + dur <= Studio::kCloseHour * 60; m += Studio::kSlotStepMinutes) {
        const long long s = dayStart + m;
        if (const long long e = s + dur; owner().isRoomOrClientBusy(roomId, opt.clientId, s, e, opt.ignoreSessionId)) continue;
        if (!owner().schedule().canTakeSession(engineerId, opt.skill, DateTime::fromMinutes(s), hours, opt.ignoreSessionId)) continue;
        result.push_back(DateTime::fromMinutes(s));
    }
    return result;
}

std::vector<DateTime> StudioSchedule::freeSlotsAnyEngineer(int roomId, const DateTime& day, double hours,
                                                   const SlotOptions& opt) const {
    owner().rooms_.get(roomId);
    if (hours < Session::kMinHours || hours > Session::kMaxHours)
        throw ValidationException("длительность должна быть от 0.5 до 12 часов");
    const long long dayStart = dayStartMinutes(day);
    const long long dur = std::llround(hours * 60.0);
    std::vector<DateTime> result;
    for (long long m = Studio::kOpenHour * 60; m + dur <= Studio::kCloseHour * 60; m += Studio::kSlotStepMinutes) {
        const long long s = dayStart + m;
        if (const long long e = s + dur; owner().isRoomOrClientBusy(roomId, opt.clientId, s, e, opt.ignoreSessionId)) continue;
        const DateTime start = DateTime::fromMinutes(s);
        const bool anyone = std::ranges::any_of(owner().engineers_, [&opt, &start, &hours, this](const SoundEngineer& eng) {
            return owner().schedule().canTakeSession(eng.getId(), opt.skill, start, hours, opt.ignoreSessionId);
        });
        if (anyone) result.push_back(start);
    }
    return result;
}

std::optional<DateTime> StudioSchedule::findFreeSlot(int roomId, int engineerId, const DateTime& day, double hours) const {
    const auto slots = owner().schedule().freeSlots(roomId, engineerId, day, hours);
    if (slots.empty()) return std::nullopt;
    return slots.front();
}

std::vector<int> StudioSchedule::moveSession(int sessionId, int roomId, const DateTime& start, AdminAction action,
                                     const std::string& note) {
    Session& s = *owner().sessions_.get(sessionId);
    if (s.status() == SessionStatus::CANCELLED)
        throw InvalidStatusTransitionException(statusLabel(s.status()), "перенос сессии");
    const StudioRoom& room = owner().rooms_.get(roomId);
    const int oldRoom = s.roomId();
    const DateTime oldStart = s.start();
    const std::vector<int> oldRented = s.rentedEquipmentIds();
    const AdminAction oldAction = s.adminAction();
    const std::string oldNote = s.adminNote();
    std::vector<int> dropped;
    s.setRoomId(roomId);
    s.setStart(start);
    try {
        for (int eqId : oldRented) {
            if (!room.hasEquipment(eqId)) {
                s.removeRentedEquipment(eqId);
                dropped.push_back(eqId);
            }
        }
        owner().checkWorkingHours(s);
        if (s.status() == SessionStatus::CONFIRMED) {
            if (owner().roomHasBrokenCriticalEquipment(roomId))
                throw EquipmentUnavailableException(std::format("в зале #{} неисправно критичное оборудование", std::to_string(roomId)));
            owner().checkAvailability(s);
            owner().checkEngineerRules(s);
        }
        s.markAdminAction(action, note);
    }
    catch (...) {
        s.setRoomId(oldRoom);
        s.setStart(oldStart);
        s.setRentedEquipment(oldRented);
        if (oldAction == AdminAction::NONE) s.markAdminAction(AdminAction::NONE, "");
        else s.markAdminAction(oldAction, oldNote);
        throw;
    }
    return dropped;
}

std::string StudioActivity::describeSession(const Session& s) const {
    const StudioRoom* room = owner().rooms_.findIf([&s](const StudioRoom& r) { return r.getId() == s.roomId(); });
    return s.typeName() + " " + s.start().toString() + (room ? ", " + room->getName() : std::string());
}

const OrderItem* StudioOrders::orderItemOfSession(int sessionId) const {
    return owner().orderItems_.findIf([sessionId](const OrderItem& i) { return i.data().sessionId == sessionId; });
}

void StudioActivity::notifySessionChange(const Session& s, NotificationType type, const std::string& title,
                                 const std::string& text, const DateTime&) {
    const OrderItem* item = owner().orderOps().orderItemOfSession(s.getId());
    const int orderId = item ? item->getOrderId() : 0;
    owner().activity().notifyClient(s.clientId(), type, title, text, NotificationLinks{orderId, s.getId(), 0});
    if (s.engineerId() != 0) owner().activity().notifyEngineer(s.engineerId(), type, title, text, NotificationLinks{orderId, s.getId(), 0});
}

// Полный возврат по оплаченной позиции сессии (отмена по вине студии). Возвращает возвращённую сумму.
double Studio::refundSessionItem(const Session& s, const DateTime& now) {
    const OrderItem* found = (*this).orderOps().orderItemOfSession(s.getId());
    if (found == nullptr) return 0.0;
    OrderItem& item = orderItems_.get(found->getId());
    if (item.status() != OrderItemStatus::PAID && item.status() != OrderItemStatus::AWAITING_CLIENT) return 0.0;
    const double amount = roundMoney(item.data().price - item.data().refundedAmount);
    item.refundFully();
    if (amount > 0.0)
        (*this).activity().notifyClient(s.clientId(), NotificationType::REFUND, "Возврат средств",
                     "По услуге «" + item.data().serviceName + "» возвращено " + util::formatMoney(amount) + ".",
                     NotificationLinks{item.getOrderId(), s.getId(), 0});
    (void)now;
    return amount;
}

void StudioSchedule::rescheduleSession(int sessionId, const DateTime& newStart, const std::string& reason, const DateTime& now) {
    const Session& s = *owner().sessions_.get(sessionId);
    if (s.status() == SessionStatus::CANCELLED)
        throw InvalidStatusTransitionException(statusLabel(s.status()), "перенос сессии");
    if (util::trim(reason).empty()) throw ValidationException("необходимо указать причину переноса");
    owner().activity().noteTime(now);
    const DateTime oldStart = s.start();
    owner().schedule().moveSession(sessionId, s.roomId(), newStart, AdminAction::RESCHEDULED, reason);
    owner().logEvent(AuditCategory::SESSIONS, std::format("Сессия #{} перенесена с {} на {}. Причина: {}",
        std::to_string(sessionId), oldStart.toString(), newStart.toString(), util::trim(reason)));
    owner().activity().notifySessionChange(s, NotificationType::SESSION_RESCHEDULED, "Сеанс перенесён",
                        "Сеанс перенесён с " + oldStart.toString() + " на " + newStart.toString() +
                            ". Причина: " + util::trim(reason), now);
}

void StudioSchedule::reassignSession(int sessionId, int newEngineerId, const std::string& reason, const DateTime& now) {
    Session& s = *owner().sessions_.get(sessionId);
    if (s.status() == SessionStatus::CANCELLED)
        throw InvalidStatusTransitionException(statusLabel(s.status()), "смена звукорежиссёра");
    if (s.type() == SessionType::RENTAL)
        throw ConstraintViolationException("у аренды зала нет звукорежиссёра");
    if (util::trim(reason).empty()) throw ValidationException("необходимо указать причину замены");
    const SoundEngineer& eng = owner().engineers_.get(newEngineerId);
    if (const auto skill = requiredSkill(s.type()); skill && !eng.hasSkill(*skill))
        throw ConstraintViolationException(std::format("звукорежиссёр #{}: {}", std::to_string(newEngineerId), engineerBlockLabel(EngineerBlock::NO_SKILL)));
    owner().activity().noteTime(now);
    const int oldEngineer = s.engineerId();
    s.setEngineerId(newEngineerId);
    try {
        if (s.status() == SessionStatus::CONFIRMED) {
            owner().checkAvailability(s);
            owner().checkEngineerRules(s);
        }
        s.markAdminAction(AdminAction::REASSIGNED, reason);
    }
    catch (...) {
        s.setEngineerId(oldEngineer);
        throw;
    }
    owner().logEvent(AuditCategory::SESSIONS, std::format("В сессии #{} звукорежиссёр заменён на #{}. Причина: {}",
        std::to_string(sessionId), std::to_string(newEngineerId), util::trim(reason)));
    const OrderItem* item = owner().orderOps().orderItemOfSession(sessionId);
    const int orderId = item ? item->getOrderId() : 0;
    owner().activity().notifyClient(s.clientId(), NotificationType::SESSION_REASSIGNED, "Изменён звукорежиссёр",
                 "В сеансе «" + owner().activity().describeSession(s) + "» назначен другой звукорежиссёр. Причина: " + util::trim(reason),
                 NotificationLinks{orderId, sessionId, 0});
    owner().activity().notifyEngineer(newEngineerId, NotificationType::TASK_ASSIGNED, "Вам назначен сеанс", owner().activity().describeSession(s), NotificationLinks{orderId, sessionId, 0});
    if (oldEngineer != 0 && oldEngineer != newEngineerId)
        owner().activity().notifyEngineer(oldEngineer, NotificationType::SESSION_REASSIGNED, "Сеанс снят с вас",
                       owner().activity().describeSession(s) + ". Причина: " + util::trim(reason), NotificationLinks{orderId, sessionId, 0});
}

void StudioSchedule::cancelSessionByAdmin(int sessionId, const std::string& reason, const DateTime& now) {
    Session& s = *owner().sessions_.get(sessionId);
    if (util::trim(reason).empty()) throw ValidationException("необходимо указать причину отмены");
    owner().activity().noteTime(now);
    s.cancel();
    s.markAdminAction(AdminAction::CANCELLED, reason);
    owner().logEvent(AuditCategory::SESSIONS, std::format("Администратор отменил сессию #{}. Причина: {}", std::to_string(sessionId), util::trim(reason)));
    for (const auto& o : owner().offers_) {
        if (o.data().sessionId == sessionId && o.isOpen()) owner().offers_.get(o.getId()).refund();
    }
    owner().activity().notifySessionChange(s, NotificationType::SESSION_CANCELLED, "Сеанс отменён",
                        owner().activity().describeSession(s) + " отменён. Причина: " + util::trim(reason), now);
    owner().refundSessionItem(s, now);
}

int StudioOrders::submitRequest(RequestData data, const DateTime& now) {
    data.id = owner().requests_.nextId();
    data.createdAt = now;
    data.status = RequestStatus::PENDING;
    data.decidedAt = DateTime();
    data.decisionNote.clear();
    data.sessionId = 0;

    if (requiresProject(data.type) && data.projectId == 0) {
        throw ConstraintViolationException("для заявки на сессию этого типа необходимо указать проект");
    }

    BookingRequest req(std::move(data));
    owner().validateRequestRefs(req);

    if (req.getProjectId() != 0) {
        const ProjectStatus st = owner().projects_.get(req.getProjectId()).getStatus();
        if (req.getType() == SessionType::MIXING && st < ProjectStatus::RECORDING) {
            throw ConstraintViolationException("сведение возможно только после этапа записи");
        }
        if (req.getType() == SessionType::MASTERING && st < ProjectStatus::MIXING) {
            throw ConstraintViolationException("мастеринг возможен только после этапа сведения");
        }
    }

    if (!(req.getDesiredStart() > now)) {
        throw ValidationException("желаемое время начала сессии должно быть позже текущего времени");
    }
    owner().checkWorkingInterval(req.getDesiredStart(), req.getHours());

    std::size_t pendingCount = 0;
    for (const auto& existing : owner().requests_) {
        if (existing.getClientId() == req.getClientId() && existing.getStatus() == RequestStatus::PENDING) {
            ++pendingCount;
            if (existing.getType() == req.getType() && existing.getDesiredStart() == req.getDesiredStart()) {
                throw ConstraintViolationException("у клиента уже есть ожидающая заявка на этот тип сессии в это время");
            }
        }
    }
    if (pendingCount >= Studio::kMaxPendingRequestsPerClient) {
        throw ConstraintViolationException(std::format("у клиента не может быть более {} ожидающих заявок одновременно", std::to_string(Studio::kMaxPendingRequestsPerClient)));
    }

    const int id = req.getId();
    const int clientId = req.getClientId();
    owner().requests_.add(std::move(req));
    owner().logEvent(AuditCategory::SESSIONS, std::format("Подана заявка #{} от клиента #{}", std::to_string(id), std::to_string(clientId)));
    return id;
}

int StudioOrders::approveRequest(int requestId, const ApprovalData& a, const DateTime& now) {
    BookingRequest& req = owner().requests_.get(requestId);
    if (req.getStatus() != RequestStatus::PENDING) {
        throw InvalidStatusTransitionException(statusLabel(req.getStatus()), statusLabel(RequestStatus::APPROVED));
    }

    SessionData sd;
    sd.clientId = req.getClientId();
    sd.projectId = req.getProjectId();
    sd.roomId = a.roomId;
    sd.engineerId = a.engineerId;
    sd.producerId = a.producerId;
    sd.start = a.start.value_or(req.getDesiredStart());
    sd.durationHours = a.hours.value_or(req.getHours());
    sd.rentedEquipmentIds = a.rentedEquipmentIds;

    const int sessionId = owner().schedule().planSession(req.getType(), std::move(sd), req.getTypeParam());
    try {
        owner().schedule().confirmSession(sessionId);
    }
    catch (...) {
        owner().schedule().removePlannedSession(sessionId);
        throw;
    }

    req.approve(sessionId, now);
    owner().logEvent(AuditCategory::SESSIONS, std::format("Одобрена заявка #{} -> создана сессия #{}", std::to_string(requestId), std::to_string(sessionId)));
    return sessionId;
}

void StudioOrders::rejectRequest(int requestId, const std::string& reason, const DateTime& now) {
    BookingRequest& req = owner().requests_.get(requestId);
    req.reject(reason, now);
    owner().logEvent(AuditCategory::SESSIONS, std::format("Отклонена заявка #{}", std::to_string(requestId)));
}

void StudioOrders::cancelRequest(int requestId, const DateTime& now) {
    BookingRequest& req = owner().requests_.get(requestId);
    req.cancel(now);
    owner().logEvent(AuditCategory::SESSIONS, std::format("Отменена заявка #{}", std::to_string(requestId)));
}

std::vector<const BookingRequest*> StudioOrders::requestsOfClient(int clientId) const {
    std::vector<const BookingRequest*> v;
    for (const auto& r : owner().requests_) {
        if (r.getClientId() == clientId) {
            v.push_back(&r);
        }
    }
    mergeSort(v, [](const BookingRequest* a, const BookingRequest* b) {
        if (a->getCreatedAt() != b->getCreatedAt()) return a->getCreatedAt() > b->getCreatedAt();
        return a->getId() > b->getId();
        });
    return v;
}

std::vector<const BookingRequest*> StudioOrders::pendingRequests() const {
    std::vector<const BookingRequest*> v;
    for (const auto& r : owner().requests_) {
        if (r.getStatus() == RequestStatus::PENDING) {
            v.push_back(&r);
        }
    }
    mergeSort(v, [](const BookingRequest* a, const BookingRequest* b) {
        if (a->getDesiredStart() != b->getDesiredStart()) return a->getDesiredStart() < b->getDesiredStart();
        return a->getId() < b->getId();
        });
    return v;
}

std::vector<Assignment> StudioOrders::availableAssignments(int requestId) const {
    const BookingRequest& req = owner().requests_.get(requestId);
    if (req.getStatus() != RequestStatus::PENDING) {
        throw ConstraintViolationException("подбор назначений доступен только для ожидающей заявки");
    }

    std::vector<int> candidateRooms;
    if (req.getPreferredRoomId() != 0) {
        owner().rooms_.get(req.getPreferredRoomId());
        candidateRooms.push_back(req.getPreferredRoomId());
    }
    else {
        for (const auto& r : owner().rooms_) {
            candidateRooms.push_back(r.getId());
        }
        mergeSort(candidateRooms, [](int a, int b) { return a < b; });
    }

    std::vector<int> candidateEngineers;
    if (req.getType() == SessionType::RENTAL) {
        candidateEngineers.push_back(0);
    }
    else if (req.getPreferredEngineerId() != 0) {
        owner().engineers_.get(req.getPreferredEngineerId());
        candidateEngineers.push_back(req.getPreferredEngineerId());
    }
    else {
        for (const auto& e : owner().engineers_) {
            candidateEngineers.push_back(e.getId());
        }
        mergeSort(candidateEngineers, [](int a, int b) { return a < b; });
    }

    std::vector<Assignment> result;
    for (int roomId : candidateRooms) {
        if (owner().roomHasBrokenCriticalEquipment(roomId)) continue;
        for (int engId : candidateEngineers) {
            if (!owner().schedule().canTakeSession(engId, requiredSkill(req.getType()), req.getDesiredStart(), req.getHours())) continue;
            if (!owner().isSlotBusy(roomId, engId, req.getClientId(), req.getDesiredStart(), req.getHours())) {
                result.push_back(Assignment{ roomId, engId });
            }
        }
    }
    return result;
}

std::vector<const Person*> StudioPeople::allPeople() const {
    std::vector<const Person*> people;
    for (const auto& c : owner().clients_) people.push_back(&c);
    for (const auto& e : owner().engineers_) people.push_back(&e);
    for (const auto& p : owner().producers_) people.push_back(&p);
    return people;
}

std::vector<const Client*> StudioPeople::findClients(const std::string& nameSubstr, double minDiscount, double maxDiscount) const {
    const std::string needle = util::toLowerUtf8(nameSubstr);
    return owner().clients_.findAll([&minDiscount, &maxDiscount, &needle](const Client& c) {
        if (c.getDiscountPercent() < minDiscount || c.getDiscountPercent() > maxDiscount) return false;
        if (needle.empty()) return true;
        return util::toLowerUtf8(c.getName()).find(needle) != std::string::npos ||
            util::toLowerUtf8(c.getBandName()).find(needle) != std::string::npos;
        });
}

std::vector<const Session*> StudioQueries::sessionsSortedByStart() const {
    std::vector<const Session*> v;
    for (const auto& s : owner().sessions_) v.push_back(s.get());
    mergeSort(v, [](const Session* a, const Session* b) {
        if (a->start() != b->start()) return a->start() < b->start();
        return a->getId() < b->getId();
        });
    return v;
}

std::vector<const Session*> StudioQueries::sessionsBetween(const DateTime& from, const DateTime& to) const {
    const long long fromMin = from.toMinutes();
    const long long toMin = to.toMinutes();
    if (toMin <= fromMin) {
        return {};
    }
    std::vector<const Session*> v;
    for (const auto& s : owner().sessions_) {
        if (s->status() == SessionStatus::CANCELLED) continue;
        const long long sMin = s->start().toMinutes();
        const long long eMin = s->end().toMinutes();
        if (sMin < toMin && fromMin < eMin) {
            v.push_back(s.get());
        }
    }
    mergeSort(v, [](const Session* a, const Session* b) {
        if (a->start() != b->start()) return a->start() < b->start();
        return a->getId() < b->getId();
        });
    return v;
}

std::vector<const Project*> StudioQueries::projectsOfClient(int clientId) const {
    std::vector<const Project*> v = owner().projects_.findAll([clientId](const Project& p) { return p.getClientId() == clientId; });
    mergeSort(v, [](const Project* a, const Project* b) { return a->getId() < b->getId(); });
    return v;
}

std::vector<const Project*> StudioQueries::projectsOfEngineer(int engineerId) const {
    std::set<int> ids;
    for (const auto& s : owner().sessions_) {
        if (s->engineerId() == engineerId && s->status() != SessionStatus::CANCELLED && s->projectId() != 0) {
            ids.insert(s->projectId());
        }
    }
    std::vector<const Project*> v;
    for (int id : ids) {
        if (const Project* p = owner().projects_.find(id)) v.push_back(p);
    }
    return v;
}

namespace {

    template <typename Pred>
    std::vector<const Session*> upcomingSessions(const Repository<std::unique_ptr<Session>>& sessions,
        const DateTime& now, std::size_t limit, Pred belongs) {
        std::vector<const Session*> v;
        for (const auto& s : sessions) {
            if (s->status() == SessionStatus::CANCELLED || !belongs(*s)) continue;
            if (s->start() < now) continue;
            v.push_back(s.get());
        }
        mergeSort(v, [](const Session* a, const Session* b) {
            if (a->start() != b->start()) return a->start() < b->start();
            return a->getId() < b->getId();
            });
        if (limit != 0 && v.size() > limit) v.resize(limit);
        return v;
    }

}

std::vector<const Session*> StudioQueries::upcomingSessionsOfClient(int clientId, const DateTime& now, std::size_t limit) const {
    return upcomingSessions(owner().sessions_, now, limit, [clientId](const Session& s) { return s.clientId() == clientId; });
}

std::vector<const Session*> StudioQueries::upcomingSessionsOfEngineer(int engineerId, const DateTime& now, std::size_t limit) const {
    return upcomingSessions(owner().sessions_, now, limit, [engineerId](const Session& s) { return s.engineerId() == engineerId; });
}

std::vector<const Track*> StudioQueries::tracksOfProject(int projectId) const {
    std::vector<const Track*> v = owner().tracks_.findAll([projectId](const Track& t) { return t.getProjectId() == projectId; });
    mergeSort(v, [](const Track* a, const Track* b) {
        if (a->getVersion() != b->getVersion()) return a->getVersion() < b->getVersion();
        return a->getId() < b->getId();
        });
    return v;
}

std::vector<const Equipment*> StudioQueries::brokenEquipment() const {
    return owner().equipment_.findAll([](const Equipment& e) { return !e.isWorking(); });
}

std::map<EquipmentType, std::vector<const Equipment*>> StudioQueries::equipmentByType() const {
    std::map<EquipmentType, std::vector<const Equipment*>> m;
    for (const auto& e : owner().equipment_) m[e.getType()].push_back(&e);
    return m;
}

std::map<std::string, int, std::less<>> StudioQueries::sessionCountByType() const {
    std::map<std::string, int, std::less<>> m;
    for (const auto& s : owner().sessions_) ++m[s->typeName()];
    return m;
}

std::map<int, double> StudioQueries::engineerHours() const {
    std::map<int, double> m;
    for (const auto& s : owner().sessions_) {
        if (s->status() == SessionStatus::CONFIRMED && s->engineerId() != 0) m[s->engineerId()] += s->durationHours();
    }
    return m;
}

std::unordered_map<int, double> StudioQueries::revenueByClient() const {
    std::unordered_map<int, double> m;
    for (const auto& i : owner().invoices_) {
        if (i.isPaid()) m[i.getClientId()] += i.getAmount();
    }
    return m;
}

std::set<std::string, std::less<>> StudioQueries::projectGenres() const {
    std::set<std::string, std::less<>> g;
    for (const auto& p : owner().projects_) g.insert(p.getGenre());
    return g;
}

const Client* StudioPeople::topClient() const {
    const auto revenue = owner().queries().revenueByClient();
    const Client* best = nullptr;
    double bestSum = 0.0;
    for (const auto& c : owner().clients_) {
        const auto it = revenue.find(c.getId());
        if (it == revenue.end()) continue;
        if (!best || it->second > bestSum) {
            best = &c;
            bestSum = it->second;
        }
    }
    return best;
}

StudioStats StudioQueries::statistics() const {
    StudioStats st;
    st.clients = owner().clients_.size();
    st.engineers = owner().engineers_.size();
    st.rooms = owner().rooms_.size();
    st.equipment = owner().equipment_.size();
    st.projects = owner().projects_.size();
    st.sessionsTotal = owner().sessions_.size();
    st.sessionsConfirmed = countIf(owner().sessions_, [](const std::unique_ptr<Session>& s) { return s->status() == SessionStatus::CONFIRMED; });
    st.sessionsCancelled = countIf(owner().sessions_, [](const std::unique_ptr<Session>& s) { return s->status() == SessionStatus::CANCELLED; });
    st.requestsTotal = owner().requests_.size();
    st.requestsPending = countIf(owner().requests_, [](const BookingRequest& r) { return r.getStatus() == RequestStatus::PENDING; });
    st.invoicesUnpaid = countIf(owner().invoices_, [](const Invoice& i) { return !i.isPaid(); });
    for (const auto& i : owner().invoices_) {
        (i.isPaid() ? st.revenuePaid : st.revenueUnpaid) += i.getAmount();
    }
    if (!owner().invoices_.empty()) {
        st.maxInvoice = maxBy(owner().invoices_, [](const Invoice& i) { return i.getAmount(); });
        st.minInvoice = minBy(owner().invoices_, [](const Invoice& i) { return i.getAmount(); });
        st.averageInvoice = (st.revenuePaid + st.revenueUnpaid) / static_cast<double>(owner().invoices_.size());
    }
    return st;
}

void StudioStorage::restore(Client c) { owner().clients_.add(std::move(c)); }
void StudioStorage::restore(SoundEngineer e) { owner().engineers_.add(std::move(e)); }
void StudioStorage::restore(Producer p) { owner().producers_.add(std::move(p)); }

void StudioStorage::restore(Equipment e) { owner().equipment_.add(std::move(e)); }

void StudioStorage::restore(StudioRoom r) {
    for (int eqId : r.equipmentIds()) owner().equipment_.get(eqId);
    for (int eqId : r.equipmentIds()) {
        if (const int other = owner().schedule().roomOfEquipment(eqId); other != 0)
            throw ConstraintViolationException(std::format("оборудование #{} уже установлено в зале #{}", std::to_string(eqId), std::to_string(other)));
    }
    owner().rooms_.add(std::move(r));
}

void StudioStorage::restore(Project p) {
    owner().clients_.get(p.getClientId());
    owner().projects_.add(std::move(p));
}

void StudioStorage::restore(std::unique_ptr<Session> s) {
    owner().validateSessionRefs(*s);
    owner().sessions_.add(std::move(s));
}

void StudioStorage::restore(Invoice i) {
    const Session& s = *owner().sessions_.get(i.getSessionId());
    owner().clients_.get(i.getClientId());
    if (s.clientId() != i.getClientId())
        throw ConstraintViolationException(std::format("счёт #{} относится к сессии другого клиента", std::to_string(i.getId())));
    owner().invoices_.add(std::move(i));
}

void StudioStorage::restore(User u) {
    owner().validateUserRefsAndLogin(u);
    owner().users_.add(std::move(u));
}

void StudioStorage::restore(Track t) {
    owner().projects_.get(t.getProjectId());
    owner().users_.get(t.getUploadedByUserId());
    owner().tracks_.add(std::move(t));
}

void StudioStorage::restore(std::unique_ptr<Service> s) {
    if (!s) throw ValidationException("услуга не задана");
    if (owner().catalog().serviceNameTaken(s->getName())) throw ValidationException("услуга с таким названием уже есть");
    owner().services_.add(std::move(s));
}

void StudioStorage::restoreTariff(int serviceId, Tariff t) {
    owner().catalog().checkTariffRoom(t);
    owner().services_.get(serviceId)->restoreTariff(std::move(t));
}

void StudioStorage::restore(AuditEntry e) {
    owner().audit_.add(std::move(e));
}

void StudioStorage::restore(Notification n) {
    const NotificationData& d = n.data();
    if (const User* u = owner().users_.findIf([&d](const User& x) { return x.getId() == d.userId; });
        u == nullptr)
        throw ConstraintViolationException(std::format("адресат уведомления #{} не найден", std::to_string(d.userId)));
    if (d.sessionId != 0) owner().sessions_.get(d.sessionId);
    owner().notifications_.add(std::move(n));
}

void StudioStorage::restore(RescheduleOffer o) {
    const RescheduleOfferData& d = o.data();
    owner().sessions_.get(d.sessionId);
    owner().clients_.get(d.clientId);
    if (d.itemId != 0) owner().orderItems_.get(d.itemId);
    for (const OfferOption& opt : d.options) owner().rooms_.get(opt.roomId);
    owner().offers_.add(std::move(o));
}

void StudioStorage::restore(Order o) {
    owner().clients_.get(o.getClientId());
    if (o.getStatus() == OrderStatus::OPEN && owner().orderOps().openOrderIdOf(o.getClientId()) != 0)
        throw ConstraintViolationException("у клиента не может быть двух открытых заказов");
    owner().orders_.add(std::move(o));
}

void StudioStorage::restore(OrderItem item) {
    const OrderItemData& d = item.data();
    const Order& order = owner().orders_.get(d.orderId);
    if (order.getClientId() != d.clientId) throw ConstraintViolationException("позиция принадлежит чужому заказу");
    if ((order.getStatus() == OrderStatus::OPEN) != (d.status == OrderItemStatus::UNPAID))
        throw ConstraintViolationException("статус позиции не соответствует статусу заказа");
    const Service& svc = *owner().services_.get(d.serviceId);
    if (d.params.tariffId != 0) svc.tariff(d.params.tariffId);
    if (d.params.roomId != 0) owner().rooms_.get(d.params.roomId);
    if (d.params.producerId != 0) owner().producers_.get(d.params.producerId);
    for (int eqId : d.params.rentedEquipmentIds) owner().equipment_.get(eqId);
    if (d.requestedEngineerId != 0) owner().engineers_.get(d.requestedEngineerId);
    if (d.engineerId != 0) owner().engineers_.get(d.engineerId);
    if (d.projectId != 0 && owner().projects_.get(d.projectId).getClientId() != d.clientId)
        throw ConstraintViolationException("проект принадлежит другому клиенту");
    if (d.sessionId != 0 && owner().sessions_.get(d.sessionId)->clientId() != d.clientId)
        throw ConstraintViolationException("сессия принадлежит другому клиенту");
    owner().orderItems_.add(std::move(item));
}

void StudioStorage::restore(BookingRequest r) {
    owner().validateRequestRefs(r);
    if (r.getStatus() == RequestStatus::APPROVED) {
        const Session& s = *owner().sessions_.get(r.getSessionId());
        if (s.clientId() != r.getClientId())
            throw ConstraintViolationException(std::format("заявка #{} связана с сессией другого клиента", std::to_string(r.getId())));
    }
    owner().requests_.add(std::move(r));
}
