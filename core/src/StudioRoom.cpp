#include "StudioRoom.h"

#include <format>
#include <iostream>

#include "Exceptions.h"
#include "Utils.h"

StudioRoom::StudioRoom(int id, const std::string& name, double recordingRatePerHour, double rentalRatePerHour)
    : name_(util::trim(name)) {
    setId(id);
    setRecordingRate(recordingRatePerHour);
    setRentalRate(rentalRatePerHour);
    if (name_.empty()) throw ValidationException("название зала не может быть пустым");
}

void StudioRoom::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void StudioRoom::setRecordingRate(double rate) {
    if (rate <= 0.0) throw ValidationException("цена часа записи должна быть положительной");
    recordingRatePerHour_ = rate;
}

void StudioRoom::setRentalRate(double rate) {
    if (rate <= 0.0) throw ValidationException("цена часа аренды должна быть положительной");
    rentalRatePerHour_ = rate;
}

StudioRoom& StudioRoom::operator+=(const Equipment& eq) {
    if (!equipmentIds_.insert(eq.getId()).second)
        throw ConstraintViolationException(std::format("оборудование #{} уже установлено в зале", std::to_string(eq.getId())));
    return *this;
}

StudioRoom& StudioRoom::operator-=(const Equipment& eq) {
    if (equipmentIds_.erase(eq.getId()) == 0)
        throw ConstraintViolationException(std::format("оборудование #{} не установлено в зале", std::to_string(eq.getId())));
    return *this;
}

std::string StudioRoom::toRecord() const {
    return util::buildRecord(
        "ROOM|",
        id_,
        "|",
        util::escape(name_),
        "|",
        util::num(recordingRatePerHour_),
        "|",
        util::num(rentalRatePerHour_),
        "|",
        util::joinInts(equipmentIds_));
}

StudioRoom StudioRoom::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 5) throw ValidationException("запись «ROOM» должна содержать 5 полей");
    StudioRoom r(util::parseInt(f[0], "id"), f[1], util::parseDouble(f[2], "цена записи"),
                 util::parseDouble(f[3], "цена аренды"));
    for (int id : util::parseIntList(f[4]))
        if (!r.equipmentIds_.insert(id).second) throw ValidationException("повтор оборудования в зале");
    return r;
}

std::ostream& StudioRoom::writeTo(std::ostream& os) const {
    const auto& r = *this;
    os << "[Зал #" << r.getId() << "] " << r.getName() << " | запись: " << util::formatMoney(r.getRecordingRatePerHour())
       << "/ч | аренда: " << util::formatMoney(r.getRentalRatePerHour()) << "/ч | оборудование: " << (r.equipmentIds().empty() ? "нет" : util::joinInts(r.equipmentIds()));
    return os;
}

std::istream& StudioRoom::readFrom(std::istream& is) {
    auto& r = *this;
    const std::string name = util::readLine(is, "Название зала");
    const double recordingRate = util::readDouble(is, "Цена часа записи, BYN");
    const double rentalRate = util::readDouble(is, "Цена часа аренды, BYN");
    StudioRoom tmp(r.getId(), name, recordingRate, rentalRate);
    for (int id : r.equipmentIds_) tmp.equipmentIds_.insert(id);
    r = std::move(tmp);
    return is;
}
