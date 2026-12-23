#include "CheckoutService.h"
#include "OperationBoundary.h"

#include <cstddef>
#include <cstdio>
#include <string_view>
#include <format>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <exception>
#include <functional>

#include "Exceptions.h"
#include "Permissions.h"
#include "Utils.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kDefaultGenre = "не указан";

fs::path pathFromUtf8(std::string_view s) {
    return fs::path(std::u8string(s.begin(), s.end()));
}

bool hasRole(const std::vector<OrderFile>& files, const char* role) {
    return std::ranges::any_of(files, [&role](const OrderFile& f) { return f.role == role; });
}

std::string safeStem(const std::string& fileName) {
    std::string stem = fs::path(fileName).stem().string();
    std::string out;
    for (char c : stem) {
        const auto byte = static_cast<std::byte>(c);
        const bool keep = std::isalnum(std::to_integer<unsigned char>(byte)) ||
                          byte == static_cast<std::byte>('-') || byte == static_cast<std::byte>('_') ||
                          byte >= std::byte{0x80};
        out += keep ? c : '_';
    }
    if (out.size() > 60) {
        out.resize(60);
        while (!out.empty() && (static_cast<std::byte>(out.back()) & std::byte{0xC0}) == std::byte{0x80}) out.pop_back();
        if (!out.empty() && static_cast<std::byte>(out.back()) >= std::byte{0xC0}) out.pop_back();
    }
    return out.empty() ? "file" : out;
}

int approveRequestWithCleanup(Studio& studio, int requestId, const ApprovalData& approval, const DateTime& now) {
    try {
        return studio.orderOps().approveRequest(requestId, approval, now);
    } catch (...) {
        studio.orderOps().discardRequest(requestId);
        throw;
    }
}

int findProjectByTitle(const Studio& studio, int clientId, std::string_view lower) {
    int projectId = 0;
    for (const Project& pr : studio.queries().projects()) {
        if (pr.getClientId() == clientId && util::toLowerUtf8(pr.getTitle()) == lower) projectId = pr.getId();
    }
    return projectId;
}

int chooseSlotEngineer(const Studio& studio, const OrderItemData& d, SessionType type, double hours) {
    if (type == SessionType::RENTAL) return 0;
    const Skill skill = *requiredSkill(type);
    const int engineerId = d.requestedEngineerId != 0
                               ? d.requestedEngineerId
                               : studio.schedule().pickEngineer(skill, d.slotStart, hours).value_or(0);
    if (engineerId == 0) throw ConstraintViolationException("на это время нет свободного звукорежиссёра");
    return engineerId;
}

void rollbackActions(const std::vector<std::function<void()>>& undo) noexcept {
        for (auto it = undo.rbegin(); it != undo.rend(); ++it) {
            operation::cleanup([&it]() {
                (*it)();
            }, "core/src/CheckoutService.cpp: best-effort operation failed; continuing without replacing the original result.\n");
        }
}

// Диагностика не должна препятствовать возврату или подменять исходную ошибку.
void auditFailedCheckout(Studio& studio, int clientId, const char* outcome) noexcept {
    try {
        studio.activity().audit(AuditCategory::PAYMENT, std::format("Оформление заказа клиента #{} отменено из-за ошибки, {}", std::to_string(clientId), outcome));
    }
    catch (...) {
        std::fputs("core/src/CheckoutService.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
        // Аудит может отказать (например, при нехватке памяти); ошибка операции сохраняется.
    }
}

// Очистка реквизитов карты в любом исходе оплаты
struct CardGuard {
    explicit CardGuard(PaymentDetails& c) : card(c) {}
    CardGuard(const CardGuard&) = delete;
    CardGuard& operator=(const CardGuard&) = delete;
    ~CardGuard() {
        try {
            card.clear();
        }
        catch (...) {
            std::fputs("core/src/CheckoutService.cpp: best-effort operation failed; continuing without replacing the original result.\n", stderr);
            // очистка реквизитов не должна выбрасывать исключения из деструктора
        }
    }
    PaymentDetails& card;
};

}  // namespace

CheckoutService::CheckoutService(Studio& studio, AuthService& auth, fs::path mediaDir)
    : studio_(studio), auth_(auth), mediaDir_(std::move(mediaDir)) {}

int CheckoutService::requireClient(Permission permission) const {
    auth_.require(permission);
    const User* u = auth_.currentUser();
    if (u == nullptr || u->getRole() != Role::CLIENT)
        throw PermissionDeniedException("покупки доступны только клиентам");
    return u->getLinkedPersonId();
}

OrderFile CheckoutService::checkFile(const OrderFile& f) const {
    OrderFile out = f;
    std::error_code ec;
    const fs::path p = pathFromUtf8(f.path);
    if (!fs::is_regular_file(p, ec) || ec) throw ValidationException("файл не найден: " + f.path);
    const auto size = fs::file_size(p, ec);
    if (ec) throw FileException("не удалось определить размер файла: " + f.path);
    if (size > static_cast<std::uintmax_t>(OrderFile::kMaxBytes)) throw ValidationException("размер файла не должен превышать 200 МБ");
    out.sizeBytes = static_cast<long long>(size);
    out.validate();
    return out;
}

CheckoutService::Plan CheckoutService::validate(const OrderItemData& d, int clientId, const DateTime& now,
                                                std::vector<OrderFile>* checkedFiles) const {
    const Service& svc = *studio_.catalog().services().get(d.serviceId);
    if (!svc.isSellable()) throw ConstraintViolationException("услуга «" + svc.getName() + "» сейчас недоступна");
    svc.validateParams(d.params);

    Plan plan;
    plan.service = &svc;
    plan.slotType = svc.slotType(d.params);
    plan.slotHours = svc.slotHours(d.params);
    const bool expectSlot = plan.slotType.has_value();
    if (expectSlot != d.hasSlot)
        throw ValidationException(expectSlot ? "для услуги «" + svc.getName() + "» нужно выбрать время"
                                             : "для услуги «" + svc.getName() + "» время не выбирается");
    plan.price = svc.price(d.params, studio_.catalog().pricingContext(clientId, d.params));

    validateDetails(d, svc, plan, clientId, checkedFiles);

    if (!expectSlot) return plan;

    validateSlot(d, clientId, now, plan);
    return plan;
}

void CheckoutService::validateDetails(const OrderItemData& d, const Service& svc, const Plan& plan, int clientId,
                                       std::vector<OrderFile>* checkedFiles) const {
    const bool expectSlot = plan.slotType.has_value();
    // Описание и файлы по шаблону мастера
    const auto text = [&d](const char* key) { return util::trim(d.details.contains(key) ? d.details.at(key) : std::string()); };
    if (const bool needsProject = svc.model() == ServiceModel::PER_TRACK || plan.slotType == SessionType::RECORDING; needsProject) {
        if (text(DetailKey::kTrackTitle).empty()) throw ValidationException("укажите название трека");
        const std::string genre = text(DetailKey::kGenre);
        Project probe(1, clientId, text(DetailKey::kTrackTitle), genre.empty() ? kDefaultGenre : genre);  // проверка названия
    }
    if (svc.wizardTemplate() == WizardTemplate::BRIEF && !expectSlot && text(DetailKey::kGenre).empty())
        throw ValidationException("укажите жанр");
    if (svc.wizardTemplate() == WizardTemplate::RELEASE &&
        (text(DetailKey::kReleaseTitle).empty() || text(DetailKey::kArtist).empty()))
        throw ValidationException("укажите название релиза и исполнителя");

    std::vector<OrderFile> files;
    for (const OrderFile& f : d.files) files.push_back(checkFile(f));
    OrderItem::validateFiles(files);
    const bool tariffSlot = svc.model() == ServiceModel::FIXED && expectSlot;
    if (const bool needsAudio = svc.wizardTemplate() == WizardTemplate::RELEASE || tariffSlot ||
                            (svc.model() == ServiceModel::PER_TRACK && d.params.online);
        needsAudio && !hasRole(files, FileRole::kAudio))
        throw ValidationException("приложите хотя бы один аудиофайл");
    if (hasRole(files, FileRole::kCover) && svc.wizardTemplate() != WizardTemplate::RELEASE)
        throw ValidationException("обложка нужна только для дистрибуции");
    if (checkedFiles != nullptr) *checkedFiles = std::move(files);

}

void CheckoutService::validateSlot(const OrderItemData& d, int clientId, const DateTime& now, const Plan& plan) const {
    // Слот
    const SessionType type = *plan.slotType;
    studio_.schedule().validateSlotInterval(d.slotStart, plan.slotHours);
    if (!(d.slotStart > now)) throw ValidationException("время начала должно быть позже текущего");
    const int roomId = d.params.roomId;
    if (!studio_.schedule().roomIsUsable(roomId)) throw EquipmentUnavailableException("в выбранном зале неисправно критичное оборудование");
    const StudioRoom& room = studio_.queries().rooms().get(roomId);
    for (int eqId : d.params.rentedEquipmentIds) {
        const Equipment& eq = studio_.queries().equipment().get(eqId);
        if (!room.hasEquipment(eqId)) throw ConstraintViolationException("оборудование «" + eq.getModel() + "» не установлено в выбранном зале");
        if (!eq.isWorking()) throw EquipmentUnavailableException("оборудование «" + eq.getModel() + "» неисправно");
    }
    if (type == SessionType::RENTAL) {
        if (d.requestedEngineerId != 0) throw ValidationException("при аренде зала звукорежиссёр не нужен");
    }
    else {
        const Skill skill = *requiredSkill(type);
        if (d.requestedEngineerId != 0) {
            const EngineerBlock block =
                studio_.schedule().engineerBlock(d.requestedEngineerId, skill, d.slotStart, plan.slotHours);
            if (block != EngineerBlock::NONE) throw ConstraintViolationException(engineerBlockLabel(block));
        }
        else if (!studio_.schedule().pickEngineer(skill, d.slotStart, plan.slotHours).has_value()) {
            throw ConstraintViolationException("на это время нет свободного звукорежиссёра");
        }
    }
    if (!studio_.schedule().slotIsFree(roomId, clientId, d.slotStart, plan.slotHours))
        throw ScheduleConflictException("выбранное время уже занято: " + d.slotStart.toString());
}

void CheckoutService::checkNoOverlap(const OrderItemData& d, double hours, int clientId, const Plan* other,
                                     int exceptItemId) const {
    const long long a = d.slotStart.toMinutes();
    const long long b = a + std::llround(hours * 60.0);
    const auto clash = [&b, &a, &d](const OrderItemData& o, double oHours) {
        const long long oa = o.slotStart.toMinutes();
        const long long ob = oa + std::llround(oHours * 60.0);
        if (oa < b && a < ob)
            throw ConstraintViolationException("позиции «" + d.serviceName + "» и «" + o.serviceName +
                                               "» пересекаются по времени: " + d.slotStart.toString());
    };
    if (other != nullptr) {
        clash(other->item->data(), other->slotHours);
        return;
    }
    for (const OrderItem* it : studio_.orderOps().itemsOfClient(clientId)) {
        if (!it->isUnpaid() || !it->data().hasSlot || it->getId() == exceptItemId) continue;
        const Service& s = *studio_.catalog().services().get(it->data().serviceId);
        clash(it->data(), s.slotHours(it->data().params));
    }
}

int CheckoutService::addItem(const NewOrderItem& n, const DateTime& now) {
    const int clientId = requireClient(Permission::PurchaseServices);
    if (unpaidItems().size() >= kMaxUnpaidItems)
        throw ConstraintViolationException("в «Мои покупки» не может быть больше 20 неоплаченных позиций");

    const Service& svc = *studio_.catalog().services().get(n.serviceId);
    OrderItemData d;
    d.clientId = clientId;
    d.serviceId = svc.getId();
    d.serviceName = svc.getName();
    d.params = n.params;
    d.details = n.details;
    d.requestedEngineerId = n.requestedEngineerId;
    d.createdAt = now;
    d.hasSlot = n.slotStart.has_value();
    if (n.slotStart) d.slotStart = *n.slotStart;
    if (svc.usesTariffs()) {
        const Tariff& t = svc.tariff(d.params.tariffId);
        d.tariffName = t.name;
        if (t.slotHours > 0.0 && t.slotRoomId != 0) {
            if (d.params.roomId != 0 && d.params.roomId != t.slotRoomId)
                throw ValidationException("слот этого тарифа возможен только в зале, указанном в тарифе");
            d.params.roomId = t.slotRoomId;
        }
    }
    for (auto& [k, v] : d.details) v = util::trim(v);
    OrderItem::validateDetails(d.details);

    std::vector<OrderFile> checked;
    d.files = n.files;
    const Plan plan = validate(d, clientId, now, &checked);
    d.files = std::move(checked);
    d.price = plan.price;
    if (d.hasSlot) checkNoOverlap(d, plan.slotHours, clientId, nullptr, 0);

    int orderId = studio_.orderOps().openOrderIdOf(clientId);
    bool createdOrder = false;
    if (orderId == 0) {
        OrderData od;
        od.clientId = clientId;
        od.createdAt = now;
        od.status = OrderStatus::OPEN;
        orderId = studio_.orderOps().addOrder(Order(od));
        createdOrder = true;
    }
    try {
        d.orderId = orderId;
        const std::string name = d.serviceName;
        const double price = d.price;
        const int itemId = studio_.orderOps().addOrderItem(OrderItem(std::move(d)));
        studio_.activity().audit(AuditCategory::ORDERS, std::format("Клиент #{} добавил в «Мои покупки» «{}» на {}", std::to_string(clientId), name, util::formatMoney(price)));
        return itemId;
    }
    catch (...) {
        if (createdOrder) studio_.orderOps().removeOrder(orderId);
        throw;
    }
}

void CheckoutService::removeItem(int itemId) {
    const int clientId = requireClient(Permission::PurchaseServices);
    const OrderItem& item = studio_.queries().orderItems().get(itemId);
    if (item.getClientId() != clientId) throw PermissionDeniedException("удаление чужой позиции");
    if (!item.isUnpaid()) throw ConstraintViolationException("оплаченную позицию удалить нельзя");
    const int orderId = item.getOrderId();
    const std::string name = item.data().serviceName;
    studio_.orderOps().removeOrderItem(itemId);
    studio_.activity().audit(AuditCategory::ORDERS, std::format("Клиент #{} удалил из «Мои покупки» «{}»", std::to_string(clientId), name));
    if (studio_.orderOps().itemsOfOrder(orderId).empty()) studio_.orderOps().removeOrder(orderId);
}

std::vector<const OrderItem*> CheckoutService::myItems() const {
    const int clientId = requireClient(Permission::ViewOwnOrders);
    return studio_.orderOps().itemsOfClient(clientId);
}

std::vector<const OrderItem*> CheckoutService::unpaidItems() const {
    const int clientId = requireClient(Permission::ViewOwnOrders);
    std::vector<const OrderItem*> v;
    for (const OrderItem* i : studio_.orderOps().itemsOfClient(clientId))
        if (i->isUnpaid()) v.push_back(i);
    std::ranges::sort(v, [](const OrderItem* a, const OrderItem* b) { return a->getId() < b->getId(); });
    return v;
}

double CheckoutService::currentPrice(const OrderItem& item) const {
    if (!item.isUnpaid()) return item.data().price;
    const Service& svc = *studio_.catalog().services().get(item.data().serviceId);
    return svc.price(item.data().params, studio_.catalog().pricingContext(item.getClientId(), item.data().params));
}

double CheckoutService::unpaidTotal(const std::vector<int>& itemIds) const {
    const int clientId = requireClient(Permission::ViewOwnOrders);
    double sum = 0.0;
    for (int id : selectItems(itemIds, clientId)) sum += currentPrice(studio_.queries().orderItems().get(id));
    return roundMoney(sum);
}

std::vector<int> CheckoutService::selectItems(const std::vector<int>& itemIds, int clientId) const {
    std::vector<int> ids;
    if (itemIds.empty()) {
        for (const OrderItem* i : studio_.orderOps().itemsOfClient(clientId))
            if (i->isUnpaid()) ids.push_back(i->getId());
        std::ranges::sort(ids);
        return ids;
    }
    for (int id : itemIds) {
        const OrderItem& item = studio_.queries().orderItems().get(id);
        if (item.getClientId() != clientId) throw PermissionDeniedException("оплата чужой позиции");
        if (!item.isUnpaid()) throw ConstraintViolationException(std::format("позиция #{} уже оплачена", std::to_string(id)));
        if (std::ranges::find(ids, id) == ids.end()) ids.push_back(id);
    }
    std::ranges::sort(ids);
    return ids;
}

CheckoutResult CheckoutService::checkout(const std::vector<int>& itemIds, IPaymentGateway& gateway,
                                         PaymentDetails& card, const DateTime& now) {
    CardGuard guard(card);
    studio_.activity().noteTime(now);
    const int clientId = requireClient(Permission::PurchaseServices);
    const std::vector<int> ids = selectItems(itemIds, clientId);
    if (ids.empty()) throw ConstraintViolationException("нет неоплаченных позиций");

    // Фаза 1: проверка всего без изменений
    std::vector<Plan> plans;
    std::vector<std::vector<OrderFile>> checkedFiles(ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        OrderItem& item = studio_.orderOps().orderItemMutable(ids[i]);
        Plan p = validate(item.data(), clientId, now, &checkedFiles[i]);
        p.item = &item;
        for (const Plan& earlier : plans)
            if (p.slotType && earlier.slotType) checkNoOverlap(item.data(), p.slotHours, clientId, &earlier, 0);
        plans.push_back(p);
    }
    double total = 0.0;
    for (const Plan& p : plans) total += p.price;
    total = roundMoney(total);

    const PaymentResult paid = gateway.charge(card, total, std::format("Оплата заказа клиента #{}", std::to_string(clientId)));
    if (!paid.success) {
        studio_.activity().audit(AuditCategory::PAYMENT, std::format("Платёж клиента #{} отклонён на {}", std::to_string(clientId), util::formatMoney(total)));
        throw PaymentException(paid.message.empty() ? "платёж отклонён" : paid.message);
    }

    // Фаза 2: фиксация. Журнал отката выполняется в обратном порядке при любом сбое.
    std::vector<std::function<void()>> undo;
    std::vector<int> created;  // созданные уведомления: нужны журналу отката
    try {
        OrderData od;
        od.clientId = clientId;
        od.createdAt = now;
        od.status = OrderStatus::PAID;
        od.discountPercent = studio_.queries().clients().get(clientId).getDiscountPercent();
        od.total = total;
        const int orderId = studio_.orderOps().addOrder(Order(od));
        undo.emplace_back([this, orderId]() { studio_.orderOps().removeOrder(orderId); });

        const fs::path orderDir = mediaDir_ / "orders" / std::to_string(orderId);
        CommitContext commit{clientId, now, orderId, orderDir, undo};

        for (std::size_t i = 0; i < plans.size(); ++i) {
            applyPlan(plans[i], checkedFiles[i], commit);
        }

        sendCheckoutNotifications(clientId, orderId, total, plans, created, undo);
    }
    catch (...) {
        rollbackActions(undo);
        try {
            gateway.refund(paid.transactionId, total);
        }
        catch (...) {
            auditFailedCheckout(studio_, clientId, "возврат платежа не подтверждён; требуется проверка");
            std::throw_with_nested(PaymentException(
                "заказ не оформлен; возврат платежа не подтверждён (транзакция " + paid.transactionId +
                "). Не повторяйте оплату до проверки возврата администратором."));
        }
        auditFailedCheckout(studio_, clientId, "платёж возвращён");
        throw;
    }

    // Успех: пустой открытый заказ больше не нужен
    if (const int openId = studio_.orderOps().openOrderIdOf(clientId); openId != 0 && studio_.orderOps().itemsOfOrder(openId).empty()) studio_.orderOps().removeOrder(openId);

    CheckoutResult result;
    result.transactionId = paid.transactionId;
    result.total = total;
    result.itemIds = ids;
    result.orderId = plans.front().item->getOrderId();
    return result;
}

void CheckoutService::applyPlan(Plan& plan, const std::vector<OrderFile>& checkedFiles, CommitContext& context) {
    const int clientId = context.clientId;
    const DateTime& now = context.now;
    const int orderId = context.orderId;
    auto& undo = context.undo;
    OrderItem& item = *plan.item;
    const OrderItemData& d = item.data();
    const OrderItem backup = item;
    const int itemId = item.getId();

    const auto text = [&d](const char* key) { return util::trim(d.details.contains(key) ? d.details.at(key) : std::string()); };

    // Проект по названию трека (повторное название использует тот же проект)
    int projectId = 0;
    if (const bool needsProject = plan.service->model() == ServiceModel::PER_TRACK || plan.slotType == SessionType::RECORDING; needsProject) {
        const std::string title = text(DetailKey::kTrackTitle);
        const std::string lower = util::toLowerUtf8(title);
        const bool needsRecordingStage =
            plan.service->model() == ServiceModel::PER_TRACK || plan.slotType == SessionType::MIXING;
        projectId = findProjectByTitle(studio_, clientId, lower);
        if (projectId == 0) {
            const std::string genre = text(DetailKey::kGenre);
            projectId = studio_.people().createProject(Project(0, clientId, title, genre.empty() ? kDefaultGenre : genre));
            const int newProjectId = projectId;
            undo.emplace_back([this, newProjectId]() { studio_.people().removeProject(newProjectId); });
        }
        // Материал принят: проект переходит на этап записи (откатить этап нельзя, он только вперёд)
        if (needsRecordingStage && studio_.queries().projects().get(projectId).getStatus() < ProjectStatus::RECORDING)
            studio_.people().advanceProject(projectId, ProjectStatus::RECORDING);
    }

    // Сессия по оплаченному слоту
    int sessionId = 0;
    int engineerId = 0;
    if (plan.slotType) {
        const SessionType type = *plan.slotType;
        engineerId = chooseSlotEngineer(studio_, d, type, plan.slotHours);
        RequestData rd;
        rd.clientId = clientId;
        rd.projectId = requiresProject(type) ? projectId : 0;
        rd.type = type;
        rd.typeParam = type == SessionType::RENTAL ? 1 : std::max(1, d.params.tracksCount);
        rd.desiredStart = d.slotStart;
        rd.hours = plan.slotHours;
        rd.preferredRoomId = d.params.roomId;
        rd.preferredEngineerId = engineerId;
        rd.comment = "Оплачено в «Мои покупки»: " + d.serviceName;
        const int requestId = studio_.orderOps().submitRequest(rd, now);
        ApprovalData ap;
        ap.roomId = d.params.roomId;
        ap.engineerId = engineerId;
        ap.producerId = d.params.producerId;
        ap.rentedEquipmentIds = d.params.rentedEquipmentIds;
        sessionId = approveRequestWithCleanup(studio_, requestId, ap, now);
        undo.emplace_back([this, requestId]() { studio_.orderOps().discardRequest(requestId); });
    }

    std::vector<OrderFile> stored = storeFiles(checkedFiles, itemId, context);

    // Возврат позиции выполняется первым (последним добавлен): проект и сессия освобождаются после него
    undo.emplace_back([this, itemId, backup]() { studio_.orderOps().orderItemMutable(itemId) = backup; });
    item.applyPayment(orderId, plan.price, engineerId, sessionId, projectId, std::move(stored));
}

void CheckoutService::sendCheckoutNotifications(int clientId, int orderId, double total,
                                                const std::vector<Plan>& plans, std::vector<int>& created,
                                                std::vector<std::function<void()>>& undo) {
    // Уведомления: клиенту, звукорежиссёрам и администраторам (откатываются вместе с оплатой)
    const auto keep = [&created](const std::vector<int>& newIds) { created.insert(created.end(), newIds.begin(), newIds.end()); };
    undo.emplace_back([this, &created]() {
        for (int id : created) studio_.activity().removeNotification(id);
    });
    keep(studio_.activity().notifyClient(clientId, NotificationType::PAYMENT_CONFIRMED, "Оплата подтверждена",
                              std::format("Заказ #{} на сумму {} оплачен. Позиций: {}.",
                                  std::to_string(orderId), util::formatMoney(total), std::to_string(plans.size())),
                              NotificationLinks{orderId, 0, 0}));
    for (const Plan& plan : plans) {
        const OrderItemData& d = plan.item->data();
        if (d.sessionId != 0) {
            if (d.engineerId != 0)
                keep(studio_.activity().notifyEngineer(d.engineerId, NotificationType::TASK_ASSIGNED, "Новый сеанс",
                                            studio_.activity().describeSession(*studio_.queries().sessions().get(d.sessionId)), NotificationLinks{orderId, d.sessionId, 0}));
        }
        else {
            keep(studio_.activity().notifyAdmins(NotificationType::NEW_QUEUE_ORDER, "Новый заказ в очереди",
                                      std::format("«{}» (клиент #{}), заказ #{}.",
                                          d.serviceName, std::to_string(clientId), std::to_string(orderId)),
                                      NotificationLinks{orderId, 0, 0}));
        }
    }
    studio_.activity().audit(AuditCategory::PAYMENT, std::format("Оплачен заказ #{} клиента #{} на {}, позиций: {}",
        std::to_string(orderId), std::to_string(clientId), util::formatMoney(total), std::to_string(plans.size())));
}

std::vector<OrderFile> CheckoutService::storeFiles(const std::vector<OrderFile>& checkedFiles, int itemId, CommitContext& context) {
    const auto& orderDir = context.orderDir;
    const int orderId = context.orderId;
    auto& undo = context.undo;
    bool& dirCreated = context.dirCreated;
    // Копирование файлов в media/orders/<orderId>/
    std::vector<OrderFile> stored;
    for (std::size_t k = 0; k < checkedFiles.size(); ++k) {
        const OrderFile& src = checkedFiles[k];
        std::error_code ec;
        if (!dirCreated) {
            fs::create_directories(orderDir, ec);
            if (ec) throw FileException("не удалось создать каталог заказа");
            dirCreated = true;
            undo.emplace_back([orderDir]() {
                std::error_code e;
                fs::remove_all(orderDir, e);
            });
        }
        const std::string ext = pathFromUtf8(src.path).extension().string();
        const std::string name = std::format("{}_{}_{}{}",
            std::to_string(itemId), std::to_string(k + 1), safeStem(pathFromUtf8(src.path).filename().string()), ext);
        fs::copy_file(pathFromUtf8(src.path), orderDir / name, fs::copy_options::none, ec);
        if (ec) throw FileException("не удалось скопировать файл: " + src.path);
        OrderFile dst;
        dst.role = src.role;
        dst.path = std::format("orders/{}/{}", std::to_string(orderId), name);
        dst.sizeBytes = src.sizeBytes;
        stored.push_back(std::move(dst));
    }

    return stored;
}
