#include "Session.h"

#include <algorithm>

#include <cmath>
#include <iostream>

#include "Exceptions.h"
#include "Pricing.h"
#include "Utils.h"

std::string typeLabel(SessionType t) {
    switch (t) {
    case SessionType::RECORDING: return "Запись";
    case SessionType::MIXING: return "Сведение";
    case SessionType::MASTERING: return "Мастеринг";
    case SessionType::REHEARSAL: return "Репетиция";
    case SessionType::RENTAL: return "Аренда";
    }
    return "Неизвестно";
}

std::string toString(SessionType t) {
    switch (t) {
        case SessionType::RECORDING: return "RECORDING";
        case SessionType::MIXING: return "MIXING";
        case SessionType::MASTERING: return "MASTERING";
        case SessionType::REHEARSAL: return "REHEARSAL";
        case SessionType::RENTAL: return "RENTAL";
    }
    return "?";
}

SessionType sessionTypeFromString(const std::string& s) {
    for (auto t : {SessionType::RECORDING, SessionType::MIXING, SessionType::MASTERING, SessionType::REHEARSAL,
                   SessionType::RENTAL})
        if (toString(t) == s) return t;
    throw ValidationException("неизвестный тип сессии: " + s);
}

bool requiresProject(SessionType t) {
    return t == SessionType::RECORDING || t == SessionType::MIXING || t == SessionType::MASTERING;
}

std::optional<Skill> requiredSkill(SessionType t) {
    switch (t) {
    case SessionType::RECORDING:
    case SessionType::REHEARSAL: return Skill::RECORDING;
    case SessionType::MIXING:
    case SessionType::MASTERING: return Skill::MIXING;
    case SessionType::RENTAL: return std::nullopt;
    }
    return std::nullopt;
}

std::string toString(AdminAction a) {
    switch (a) {
        case AdminAction::NONE: return "NONE";
        case AdminAction::RESCHEDULED: return "RESCHEDULED";
        case AdminAction::REASSIGNED: return "REASSIGNED";
        case AdminAction::CANCELLED: return "CANCELLED";
        case AdminAction::ROOM_CHANGED: return "ROOM_CHANGED";
    }
    return "?";
}

std::string adminActionLabel(AdminAction a) {
    switch (a) {
        case AdminAction::NONE: return "";
        case AdminAction::RESCHEDULED: return "перенесена администратором";
        case AdminAction::REASSIGNED: return "звукорежиссёр изменён администратором";
        case AdminAction::CANCELLED: return "отменена администратором";
        case AdminAction::ROOM_CHANGED: return "зал заменён студией";
    }
    return "?";
}

AdminAction adminActionFromString(const std::string& s) {
    for (auto a : {AdminAction::NONE, AdminAction::RESCHEDULED, AdminAction::REASSIGNED, AdminAction::CANCELLED,
                   AdminAction::ROOM_CHANGED})
        if (toString(a) == s) return a;
    throw ValidationException("неизвестное действие администратора: " + s);
}

std::string toString(SessionStatus s) {
    switch (s) {
        case SessionStatus::PLANNED: return "PLANNED";
        case SessionStatus::CONFIRMED: return "CONFIRMED";
        case SessionStatus::CANCELLED: return "CANCELLED";
    }
    return "?";
}

std::string statusLabel(SessionStatus s) {
    switch (s) {
        case SessionStatus::PLANNED: return "запланирована";
        case SessionStatus::CONFIRMED: return "подтверждена";
        case SessionStatus::CANCELLED: return "отменена";
    }
    return "?";
}

SessionStatus sessionStatusFromString(const std::string& s) {
    for (auto t : {SessionStatus::PLANNED, SessionStatus::CONFIRMED, SessionStatus::CANCELLED})
        if (toString(t) == s) return t;
    throw ValidationException("неизвестный статус сессии: " + s);
}

Session::Session(SessionData data, bool engineerRequired) : d_(std::move(data)) {
    if (d_.id < 0) throw ValidationException("id не может быть отрицательным");
    if (d_.clientId <= 0 || d_.roomId <= 0) throw ValidationException("в сессии должны быть указаны клиент и зал");
    if (d_.engineerId < 0 || (engineerRequired && d_.engineerId == 0))
        throw ValidationException("в сессии должен быть указан звукорежиссёр");
    if (d_.projectId < 0 || d_.producerId < 0) throw ValidationException("неверный идентификатор проекта/продюсера");
    if (!(d_.durationHours >= kMinHours && d_.durationHours <= kMaxHours))
        throw ValidationException("длительность сессии должна быть от 0.5 до 12 часов");
    d_.adminNote = util::trim(d_.adminNote);
    if (util::utf8Length(d_.adminNote) > kMaxAdminNoteLength)
        throw ValidationException("причина изменения сессии не должна превышать 300 символов");
    if ((d_.adminAction == AdminAction::NONE) != d_.adminNote.empty())
        throw ValidationException("причина указывается тогда и только тогда, когда администратор менял сессию");
}

DateTime Session::end() const {
    return d_.start.plusMinutes(std::llround(d_.durationHours * 60.0));
}

void Session::setRoomId(int roomId) {
    if (roomId <= 0) throw ValidationException("в сессии должен быть указан зал");
    d_.roomId = roomId;
}

void Session::setEngineerId(int engineerId) {
    if (engineerId < 0 || (engineerId == 0 && type() != SessionType::RENTAL))
        throw ValidationException("в сессии должен быть указан звукорежиссёр");
    d_.engineerId = engineerId;
}

void Session::markAdminAction(AdminAction action, std::string note) {
    note = util::trim(note);
    if (action == AdminAction::NONE) {
        d_.adminAction = action;
        d_.adminNote.clear();
        return;
    }
    if (note.empty()) throw ValidationException("необходимо указать причину изменения сессии");
    if (util::utf8Length(note) > kMaxAdminNoteLength)
        throw ValidationException("причина изменения сессии не должна превышать 300 символов");
    d_.adminAction = action;
    d_.adminNote = std::move(note);
}

void Session::replaceRentedEquipment(int oldId, int newId) {
    for (int& id : d_.rentedEquipmentIds)
        if (id == oldId) id = newId;
}

void Session::removeRentedEquipment(int id) {
    d_.rentedEquipmentIds.erase(std::remove(d_.rentedEquipmentIds.begin(), d_.rentedEquipmentIds.end(), id),
                                d_.rentedEquipmentIds.end());
}

void Session::confirm() {
    if (d_.status != SessionStatus::PLANNED)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(SessionStatus::CONFIRMED));
    d_.status = SessionStatus::CONFIRMED;
}

void Session::cancel() {
    if (d_.status == SessionStatus::CANCELLED)
        throw InvalidStatusTransitionException(statusLabel(d_.status), statusLabel(SessionStatus::CANCELLED));
    d_.status = SessionStatus::CANCELLED;
}

bool Session::overlaps(const Session& o) const {
    return start().toMinutes() < o.end().toMinutes() && o.start().toMinutes() < end().toMinutes();
}

double Session::applyDiscount(double sum, double discountPercent) {
    return discountedPrice(sum, discountPercent);
}

void Session::printInfo(std::ostream& os) const {
    os << "[Сессия #" << getId() << " | " << typeName() << "] " << start() << " – " << end() << " (" << d_.durationHours
       << " ч) | клиент #" << d_.clientId << " | ";
    if (d_.engineerId != 0) os << "инженер #" << d_.engineerId;
    else os << "без звукорежиссёра";
    os << " | зал #" << d_.roomId;
    if (d_.projectId) os << " | проект #" << d_.projectId;
    if (d_.producerId) os << " | продюсер #" << d_.producerId;
    os << " | " << paramLabel() << ": " << param() << " | " << statusLabel(d_.status);
}

std::string Session::toRecord() const {
    return "SESSION|" + toString(type()) + "|" + std::to_string(d_.id) + "|" + std::to_string(d_.clientId) + "|" +
           std::to_string(d_.engineerId) + "|" + std::to_string(d_.roomId) + "|" + std::to_string(d_.projectId) +
           "|" + std::to_string(d_.producerId) + "|" + d_.start.toString() + "|" + util::num(d_.durationHours) + "|" +
           toString(d_.status) + "|" + util::joinInts(d_.rentedEquipmentIds) + "|" + std::to_string(param()) + "|" +
           toString(d_.adminAction) + "|" + util::escape(d_.adminNote);
}

std::ostream& operator<<(std::ostream& os, const Session& s) {
    s.printInfo(os);
    return os;
}

namespace {
int requirePositive(int v, const char* what) {
    if (v < 1) throw ValidationException(std::string(what) + " должно быть не меньше 1");
    return v;
}

int requireInRange(int v, int maxValue, const char* what) {
    if (v < 1 || v > maxValue) throw ValidationException(std::string(what) + " должно быть от 1 до " + std::to_string(maxValue));
    return v;
}
}  // namespace

RecordingSession::RecordingSession(SessionData d, int n) : Session(std::move(d), true), tracks_(requirePositive(n, "число треков")) {}
MixingSession::MixingSession(SessionData d, int n)
    : Session(std::move(d), true), tracks_(requireInRange(n, kMaxTracks, "число треков")) {}
MasteringSession::MasteringSession(SessionData d, int n) : Session(std::move(d), true), tracks_(requirePositive(n, "число треков")) {}
RehearsalSession::RehearsalSession(SessionData d, int n) : Session(std::move(d), true), musicians_(requirePositive(n, "число музыкантов")) {}
RentalSession::RentalSession(SessionData d, int n) : Session(std::move(d), false), guests_(requirePositive(n, "число гостей")) {}

double RecordingSession::calculateCost(const CostContext& c) const {
    return applyDiscount((c.roomRecordingRate + c.producerRate) * durationHours() + c.rentalSum, c.discountPercent);
}

double MixingSession::calculateCost(const CostContext& c) const {
    return applyDiscount(c.trackPrice * tracks_, c.discountPercent);
}

double MasteringSession::calculateCost(const CostContext& c) const {
    return applyDiscount(c.trackPrice * tracks_, c.discountPercent);
}

double RehearsalSession::calculateCost(const CostContext& c) const {
    return applyDiscount((c.roomRecordingRate + c.producerRate) * durationHours() + c.rentalSum, c.discountPercent);
}

double RentalSession::calculateCost(const CostContext& c) const {
    return applyDiscount(c.roomRentalRate * durationHours() + c.rentalSum, c.discountPercent);
}

std::unique_ptr<Session> makeSession(SessionType type, SessionData data, int param) {
    switch (type) {
        case SessionType::RECORDING: return std::make_unique<RecordingSession>(std::move(data), param);
        case SessionType::MIXING: return std::make_unique<MixingSession>(std::move(data), param);
        case SessionType::MASTERING: return std::make_unique<MasteringSession>(std::move(data), param);
        case SessionType::REHEARSAL: return std::make_unique<RehearsalSession>(std::move(data), param);
        case SessionType::RENTAL: return std::make_unique<RentalSession>(std::move(data), param);
    }
    throw ValidationException("неизвестный тип сессии");
}

std::unique_ptr<Session> sessionFromFields(const std::vector<std::string>& f) {
    if (f.size() != 14) throw ValidationException("запись «SESSION» должна содержать 14 полей");
    SessionData d;
    const SessionType type = sessionTypeFromString(f[0]);
    d.id = util::parseInt(f[1], "id");
    d.clientId = util::parseInt(f[2], "клиент");
    d.engineerId = util::parseInt(f[3], "инженер");
    d.roomId = util::parseInt(f[4], "зал");
    d.projectId = util::parseInt(f[5], "проект");
    d.producerId = util::parseInt(f[6], "продюсер");
    d.start = DateTime::parse(f[7]);
    d.durationHours = util::parseDouble(f[8], "длительность");
    d.status = sessionStatusFromString(f[9]);
    d.rentedEquipmentIds = util::parseIntList(f[10]);
    d.adminAction = adminActionFromString(f[12]);
    d.adminNote = f[13];
    return makeSession(type, std::move(d), util::parseInt(f[11], "параметр"));
}
