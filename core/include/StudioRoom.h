#pragma once
#include <iosfwd>
#include <set>
#include <string>
#include <vector>

#include "Equipment.h"

// Тон-зал / аппаратная. Хранит идентификаторы установленного оборудования.
class StudioRoom {
public:
    StudioRoom() = default;
    StudioRoom(const StudioRoom&) = default;
    StudioRoom(StudioRoom&&) noexcept = default;
    StudioRoom& operator=(const StudioRoom&) = default;
    StudioRoom& operator=(StudioRoom&&) noexcept = default;
    ~StudioRoom() = default;
    StudioRoom(int id, const std::string& name, double recordingRatePerHour, double rentalRatePerHour);

    int getId() const { return id_; }
    const std::string& getName() const { return name_; }
    double getRecordingRatePerHour() const { return recordingRatePerHour_; }  // запись со звукорежиссёром
    double getRentalRatePerHour() const { return rentalRatePerHour_; }        // аренда без работника
    const std::set<int>& equipmentIds() const { return equipmentIds_; }
    bool hasEquipment(int equipmentId) const { return equipmentIds_.contains(equipmentId); }

    void setId(int id);
    void setRecordingRate(double rate);
    void setRentalRate(double rate);

    // Лаб. 2: += добавляет оборудование в зал, -= убирает
    StudioRoom& operator+=(const Equipment& eq);
    StudioRoom& operator-=(const Equipment& eq);

    std::string toRecord() const;
    static StudioRoom fromFields(const std::vector<std::string>& f);

    bool operator==(const StudioRoom& o) const { return id_ == o.id_; }


private:
    int id_ = 0;
    std::string name_;
    double recordingRatePerHour_ = 1.0;
    double rentalRatePerHour_ = 1.0;
    std::set<int> equipmentIds_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const StudioRoom& r) { return r.writeTo(os); }

private:
    std::istream& readFrom(std::istream& is);
    friend std::istream& operator>>(std::istream& is, StudioRoom& r) { return r.readFrom(is); }
};

