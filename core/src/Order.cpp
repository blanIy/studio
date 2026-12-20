#include "Order.h"

#include <algorithm>
#include <cctype>
#include <ostream>

#include "Exceptions.h"
#include "Utils.h"

namespace {

constexpr char kPairSeparator = '\x1E';
constexpr char kKeyValueSeparator = '\x1F';

bool hasForbiddenControl(const std::string& s, bool allowNewline) {
    return std::any_of(s.begin(), s.end(), [&allowNewline](unsigned char c) {
        if (c == '\n' || c == '\t' || c == '\r') return !allowNewline;
        return c < 0x20;
    });
}

std::string lowerExtension(const std::string& path) {
    const auto slash = path.find_last_of("/\\");
    const std::string name = slash == std::string::npos ? path : path.substr(slash + 1);
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot + 1 >= name.size()) return "";
    std::string ext = name.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

bool isOneOf(const std::string& v, std::initializer_list<const char*> list) {
    return std::any_of(list.begin(), list.end(), [&v](const char* x) { return v == x; });
}

std::vector<std::string> splitBy(const std::string& s, char sep) {
    std::vector<std::string> out;
    if (s.empty()) return out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        }
        else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

std::string encodeDetails(const std::map<std::string, std::string>& details) {
    std::string out;
    for (const auto& [k, v] : details) {
        if (!out.empty()) out += kPairSeparator;
        out += k;
        out += kKeyValueSeparator;
        out += v;
    }
    return out;
}

std::map<std::string, std::string> decodeDetails(const std::string& s) {
    std::map<std::string, std::string> out;
    for (const std::string& pair : splitBy(s, kPairSeparator)) {
        const auto parts = splitBy(pair, kKeyValueSeparator);
        if (parts.size() != 2) throw ValidationException("повреждённое поле деталей заказа");
        if (!out.emplace(parts[0], parts[1]).second) throw ValidationException("повторяющийся ключ в деталях заказа");
    }
    return out;
}

std::string encodeFiles(const std::vector<OrderFile>& files) {
    std::string out;
    for (const OrderFile& f : files) {
        if (!out.empty()) out += kPairSeparator;
        out += f.role;
        out += kKeyValueSeparator;
        out += f.path;
        out += kKeyValueSeparator;
        out += std::to_string(f.sizeBytes);
    }
    return out;
}

std::vector<OrderFile> decodeFiles(const std::string& s) {
    std::vector<OrderFile> out;
    for (const std::string& item : splitBy(s, kPairSeparator)) {
        const auto parts = splitBy(item, kKeyValueSeparator);
        if (parts.size() != 3) throw ValidationException("повреждённое поле файлов заказа");
        OrderFile f;
        f.role = parts[0];
        f.path = parts[1];
        f.sizeBytes = util::parseInt(parts[2], "размер файла");
        out.push_back(std::move(f));
    }
    return out;
}

}  // namespace

std::string toString(OrderItemStatus s) {
    switch (s) {
        case OrderItemStatus::UNPAID: return "UNPAID";
        case OrderItemStatus::PAID: return "PAID";
        case OrderItemStatus::IN_PROGRESS: return "IN_PROGRESS";
        case OrderItemStatus::DONE: return "DONE";
        case OrderItemStatus::AWAITING_CLIENT: return "AWAITING_CLIENT";
        case OrderItemStatus::REFUNDED: return "REFUNDED";
    }
    return "?";
}

std::string statusLabel(OrderItemStatus s) {
    switch (s) {
        case OrderItemStatus::UNPAID: return "Не оплачено";
        case OrderItemStatus::PAID: return "Оплачено";
        case OrderItemStatus::IN_PROGRESS: return "В работе";
        case OrderItemStatus::DONE: return "Выполнено";
        case OrderItemStatus::AWAITING_CLIENT: return "Ждёт решения клиента";
        case OrderItemStatus::REFUNDED: return "Возврат";
    }
    return "?";
}

OrderItemStatus orderItemStatusFromString(const std::string& s) {
    for (auto v : {OrderItemStatus::UNPAID, OrderItemStatus::PAID, OrderItemStatus::IN_PROGRESS, OrderItemStatus::DONE,
                   OrderItemStatus::AWAITING_CLIENT, OrderItemStatus::REFUNDED})
        if (toString(v) == s) return v;
    throw ValidationException("неизвестный статус позиции заказа: " + s);
}

std::string toString(OrderStatus s) {
    return s == OrderStatus::OPEN ? "OPEN" : "PAID";
}

OrderStatus orderStatusFromString(const std::string& s) {
    if (s == "OPEN") return OrderStatus::OPEN;
    if (s == "PAID") return OrderStatus::PAID;
    throw ValidationException("неизвестный статус заказа: " + s);
}

// ---------- OrderFile ----------

void OrderFile::validate() const {
    if (!isOneOf(role, {FileRole::kAudio, FileRole::kReference, FileRole::kCover}))
        throw ValidationException("неизвестная роль файла: " + role);
    if (path.empty() || hasForbiddenControl(path, false)) throw ValidationException("путь к файлу указан неверно");
    const std::string ext = lowerExtension(path);
    if (role == FileRole::kCover) {
        if (!isOneOf(ext, {"png", "jpg", "jpeg"})) throw ValidationException("обложка должна быть в формате PNG или JPG");
    }
    else if (!isOneOf(ext, {"wav", "mp3", "flac", "ogg", "zip"})) {
        throw ValidationException("допустимые форматы файлов: WAV, MP3, FLAC, OGG, ZIP");
    }
    if (sizeBytes < 0 || sizeBytes > kMaxBytes) throw ValidationException("размер файла не должен превышать 200 МБ");
}

// ---------- OrderItem ----------

void OrderItem::validateDetails(const std::map<std::string, std::string>& details) {
    if (details.size() > kMaxDetails) throw ValidationException("слишком много полей в описании заказа");
    for (const auto& [k, v] : details) {
        if (k.empty() || k.size() > 40 ||
            !std::all_of(k.begin(), k.end(), [](unsigned char c) { return std::isalnum(c) || c == '_'; }))
            throw ValidationException("ключ описания заказа указан неверно");
        if (util::utf8Length(v) > kMaxDetailLength)
            throw ValidationException("поле «" + k + "» не должно быть длиннее 1000 символов");
        if (hasForbiddenControl(v, true)) throw ValidationException("поле «" + k + "» содержит недопустимые символы");
    }
}

void OrderItem::validateFiles(const std::vector<OrderFile>& files) {
    if (files.size() > kMaxFiles) throw ValidationException("к позиции можно приложить не больше 10 файлов");
    for (const OrderFile& f : files) f.validate();
}

OrderItem::OrderItem(OrderItemData data) : d_(std::move(data)) {
    validate();
}

void OrderItem::validate() const {
    if (d_.id < 0 || d_.orderId <= 0 || d_.clientId <= 0 || d_.serviceId <= 0)
        throw ValidationException("позиция заказа должна быть связана с заказом, клиентом и услугой");
    if (d_.serviceName.empty() || d_.tariffName.size() > 200 || d_.serviceName.size() > 400)
        throw ValidationException("название услуги в позиции указано неверно");
    if (d_.price < 0.0) throw ValidationException("цена позиции не может быть отрицательной");
    if (d_.refundedAmount < 0.0 || d_.refundedAmount > d_.price + 0.005)
        throw ValidationException("сумма возврата должна быть от нуля до цены позиции");
    if (d_.status == OrderItemStatus::UNPAID && d_.refundedAmount != 0.0)
        throw ValidationException("у неоплаченной позиции не бывает возврата");
    if (d_.params.tariffId < 0 || d_.params.roomId < 0 || d_.params.producerId < 0 || d_.params.tracksCount < 0 ||
        d_.params.hours < 0.0 || d_.requestedEngineerId < 0 || d_.engineerId < 0 || d_.sessionId < 0 || d_.projectId < 0)
        throw ValidationException("параметры позиции заказа указаны неверно");
    validateDetails(d_.details);
    validateFiles(d_.files);
    if (!d_.hasSlot && d_.sessionId != 0) throw ValidationException("у позиции без слота не может быть сессии");
    if (d_.status == OrderItemStatus::UNPAID) {
        if (d_.sessionId != 0 || d_.projectId != 0 || d_.engineerId != 0)
            throw ValidationException("у неоплаченной позиции не может быть сессии, проекта и исполнителя");
    }
    else if (d_.hasSlot && d_.sessionId == 0) {
        throw ValidationException("у оплаченной позиции со слотом должна быть сессия");
    }
}

std::string OrderItem::detail(const std::string& key) const {
    const auto it = d_.details.find(key);
    return it == d_.details.end() ? std::string() : it->second;
}

void OrderItem::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    d_.id = id;
}

void OrderItem::setPrice(double price) {
    if (d_.status != OrderItemStatus::UNPAID) throw InvalidStatusTransitionException(statusLabel(d_.status), "изменение цены");
    if (price < 0.0) throw ValidationException("цена позиции не может быть отрицательной");
    d_.price = price;
}

void OrderItem::applyPayment(int orderId, double price, int engineerId, int sessionId, int projectId,
                             std::vector<OrderFile> storedFiles) {
    if (d_.status != OrderItemStatus::UNPAID)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::PAID));
    OrderItemData next = d_;
    next.orderId = orderId;
    next.price = price;
    next.engineerId = engineerId;
    next.sessionId = sessionId;
    next.projectId = projectId;
    next.files = std::move(storedFiles);
    next.status = OrderItemStatus::PAID;
    OrderItem check(std::move(next));  // проверка инвариантов до изменения состояния
    d_ = check.d_;
}

void OrderItem::assignExecutor(int engineerId) {
    if (engineerId <= 0) throw ValidationException("исполнитель не указан");
    if (d_.hasSlot) throw ConstraintViolationException("у записи в расписании исполнитель назначается в сессии");
    if (d_.status != OrderItemStatus::PAID && d_.status != OrderItemStatus::IN_PROGRESS)
        throw InvalidStatusTransitionException(statusLabel(d_.status), "назначение исполнителя");
    d_.engineerId = engineerId;
}

void OrderItem::start() {
    if (d_.status != OrderItemStatus::PAID)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::IN_PROGRESS));
    if (d_.engineerId == 0) throw ConstraintViolationException("сначала нужно назначить исполнителя");
    d_.status = OrderItemStatus::IN_PROGRESS;
}

void OrderItem::addRefund(double amount) {
    if (d_.status == OrderItemStatus::UNPAID) throw InvalidStatusTransitionException(statusLabel(d_.status), "возврат");
    if (amount <= 0.0) throw ValidationException("сумма возврата должна быть положительной");
    d_.refundedAmount = roundMoney(std::min(d_.price, d_.refundedAmount + amount));
}

void OrderItem::markAwaitingClient() {
    if (d_.status != OrderItemStatus::PAID)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::AWAITING_CLIENT));
    d_.status = OrderItemStatus::AWAITING_CLIENT;
}

void OrderItem::resumeAfterOffer() {
    if (d_.status != OrderItemStatus::AWAITING_CLIENT)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::PAID));
    d_.status = OrderItemStatus::PAID;
}

void OrderItem::refundFully() {
    if (d_.status != OrderItemStatus::PAID && d_.status != OrderItemStatus::AWAITING_CLIENT)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::REFUNDED));
    d_.refundedAmount = d_.price;
    d_.status = OrderItemStatus::REFUNDED;
}

void OrderItem::finish(const DateTime& at) {
    if (d_.status != OrderItemStatus::PAID && d_.status != OrderItemStatus::IN_PROGRESS)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(OrderItemStatus::DONE));
    d_.status = OrderItemStatus::DONE;
    d_.completedAt = at;
}

std::string OrderItem::toRecord() const {
    return "ORDERITEM|" + std::to_string(d_.id) + "|" + std::to_string(d_.orderId) + "|" + std::to_string(d_.clientId) +
           "|" + std::to_string(d_.serviceId) + "|" + util::escape(d_.serviceName) + "|" + util::escape(d_.tariffName) +
           "|" + std::to_string(d_.params.tariffId) + "|" + std::to_string(d_.params.roomId) + "|" +
           std::to_string(d_.params.producerId) + "|" + util::num(d_.params.hours) + "|" +
           std::to_string(d_.params.tracksCount) + "|" + (d_.params.online ? "1" : "0") + "|" +
           util::joinInts(d_.params.rentedEquipmentIds) + "|" + util::num(d_.price) + "|" + util::num(d_.refundedAmount) + "|" + (d_.hasSlot ? "1" : "0") + "|" +
           (d_.hasSlot ? d_.slotStart.toString() : std::string()) + "|" + std::to_string(d_.requestedEngineerId) + "|" + std::to_string(d_.engineerId) +
           "|" + std::to_string(d_.sessionId) + "|" + std::to_string(d_.projectId) + "|" +
           util::escape(encodeDetails(d_.details)) + "|" + util::escape(encodeFiles(d_.files)) + "|" + toString(d_.status) +
           "|" + d_.createdAt.toString() + "|" +
           (d_.status == OrderItemStatus::DONE ? d_.completedAt.toString() : std::string());
}

OrderItem OrderItem::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 26) throw ValidationException("запись «ORDERITEM» должна содержать 26 полей");
    OrderItemData d;
    d.id = util::parseInt(f[0], "id позиции");
    d.orderId = util::parseInt(f[1], "заказ");
    d.clientId = util::parseInt(f[2], "клиент");
    d.serviceId = util::parseInt(f[3], "услуга");
    d.serviceName = f[4];
    d.tariffName = f[5];
    d.params.tariffId = util::parseInt(f[6], "тариф");
    d.params.roomId = util::parseInt(f[7], "зал");
    d.params.producerId = util::parseInt(f[8], "продюсер");
    d.params.hours = util::parseDouble(f[9], "часы");
    d.params.tracksCount = util::parseInt(f[10], "треки");
    if (f[11] != "0" && f[11] != "1") throw ValidationException("флаг online должен быть 0 или 1");
    d.params.online = f[11] == "1";
    d.params.rentedEquipmentIds = util::parseIntList(f[12]);
    d.price = util::parseDouble(f[13], "цена");
    d.refundedAmount = util::parseDouble(f[14], "возврат");
    if (f[15] != "0" && f[15] != "1") throw ValidationException("флаг слота должен быть 0 или 1");
    d.hasSlot = f[15] == "1";
    if (d.hasSlot) d.slotStart = DateTime::parse(f[16]);
    else if (!util::trim(f[16]).empty()) throw ValidationException("у позиции без слота не может быть времени начала");
    d.requestedEngineerId = util::parseInt(f[17], "запрошенный инженер");
    d.engineerId = util::parseInt(f[18], "исполнитель");
    d.sessionId = util::parseInt(f[19], "сессия");
    d.projectId = util::parseInt(f[20], "проект");
    d.details = decodeDetails(f[21]);
    d.files = decodeFiles(f[22]);
    d.status = orderItemStatusFromString(f[23]);
    d.createdAt = DateTime::parse(f[24]);
    if (!util::trim(f[25]).empty()) d.completedAt = DateTime::parse(f[25]);
    if (d.status == OrderItemStatus::DONE && util::trim(f[25]).empty())
        throw ValidationException("у выполненной позиции должна быть дата выполнения");
    return OrderItem(std::move(d));
}

// ---------- Order ----------

Order::Order(OrderData data) : d_(std::move(data)) {
    if (d_.id < 0 || d_.clientId <= 0) throw ValidationException("заказ должен принадлежать клиенту");
    if (d_.discountPercent < 0.0 || d_.discountPercent > 100.0) throw ValidationException("скидка должна быть от 0 до 100%");
    if (d_.total < 0.0) throw ValidationException("сумма заказа не может быть отрицательной");
    if (d_.status == OrderStatus::OPEN && (d_.total != 0.0 || d_.discountPercent != 0.0))
        throw ValidationException("у открытого заказа нет итоговой суммы и скидки");
}

void Order::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    d_.id = id;
}

std::string Order::toRecord() const {
    return "ORDER|" + std::to_string(d_.id) + "|" + std::to_string(d_.clientId) + "|" + d_.createdAt.toString() + "|" +
           toString(d_.status) + "|" + util::num(d_.discountPercent) + "|" + util::num(d_.total);
}

Order Order::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 6) throw ValidationException("запись «ORDER» должна содержать 6 полей");
    OrderData d;
    d.id = util::parseInt(f[0], "id заказа");
    d.clientId = util::parseInt(f[1], "клиент");
    d.createdAt = DateTime::parse(f[2]);
    d.status = orderStatusFromString(f[3]);
    d.discountPercent = util::parseDouble(f[4], "скидка");
    d.total = util::parseDouble(f[5], "сумма");
    return Order(std::move(d));
}

std::ostream& operator<<(std::ostream& os, const OrderItem& item) {
    const OrderItemData& d = item.data();
    os << "[Позиция #" << d.id << " | " << statusLabel(d.status) << "] " << d.serviceName;
    if (!d.tariffName.empty()) os << " / " << d.tariffName;
    os << " | " << util::formatMoney(d.price);
    if (d.hasSlot) os << " | слот: " << d.slotStart;
    return os;
}

std::ostream& operator<<(std::ostream& os, const Order& order) {
    os << "[Заказ #" << order.getId() << " | " << (order.getStatus() == OrderStatus::OPEN ? "Мои покупки (не оплачено)" : "Оплачен")
       << "] клиент #" << order.getClientId() << " | " << order.getCreatedAt();
    if (order.getStatus() == OrderStatus::PAID) os << " | итого: " << util::formatMoney(order.getTotal());
    return os;
}
