#pragma once
#include <iosfwd>
#include <string>
#include <vector>

enum class EquipmentType { MIC, CONSOLE, INSTRUMENT, MONITOR };

std::string toString(EquipmentType t);                 
std::string typeLabel(EquipmentType t);                
EquipmentType equipmentTypeFromString(const std::string& s);

class Equipment {
public:
    Equipment() = default;
    Equipment(int id, const std::string& model, EquipmentType type, double rentalFee = 0.0, bool critical = false,
              bool working = true);

    int getId() const { return id_; }
    const std::string& getModel() const { return model_; }
    EquipmentType getType() const { return type_; }
    double getRentalFee() const { return rentalFee_; }  
    bool isCritical() const { return critical_; }       
    bool isWorking() const { return working_; }

    void setId(int id);
    void markForRepair() { working_ = false; }
    void markRepaired() { working_ = true; }

    std::string toRecord() const;
    static Equipment fromFields(const std::vector<std::string>& f);

    bool operator==(const Equipment& o) const { return id_ == o.id_; }

private:
    int id_ = 0;
    std::string model_;
    EquipmentType type_ = EquipmentType::MIC;
    double rentalFee_ = 0.0;
    bool critical_ = false;
    bool working_ = true;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Equipment& e) { return e.writeTo(os); }

private:
    std::istream& readFrom(std::istream& is);
    friend std::istream& operator>>(std::istream& is, Equipment& e) { return e.readFrom(is); }
};

