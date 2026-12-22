#pragma once
#include <compare>
#include <iosfwd>
#include <string>
#include <vector>

#include "Skills.h"

enum class PersonType { CLIENT, ENGINEER, PRODUCER };

// Абстрактная база иерархии «участники студии» (лаб. 3, 4).
class Person {
public:
    virtual ~Person() = default;

    int getId() const { return id_; }
    const std::string& getName() const { return name_; }
    const std::string& getPhone() const { return phone_; }
    const std::string& getEmail() const { return email_; }

    void setId(int id);
    void setName(std::string name);
    void setPhone(std::string phone);
    void setEmail(std::string email);

    // Полиморфный интерфейс
    virtual PersonType type() const = 0;                 // чисто виртуальный
    virtual std::string typeName() const = 0;            // чисто виртуальный
    virtual void printInfo(std::ostream& os) const = 0;  // чисто виртуальный
    virtual double hourlyCost() const = 0;               // стоимость часа работы (0 для клиента)
    virtual std::string toRecord() const = 0;            // строка для файла


protected:
    Person() = default;
    Person(int id, std::string name, std::string phone, std::string email);
    // Копирование разрешено только наследникам — защита от срезки объектов.
    Person(const Person&) = default;
    Person(Person&&) = default;
    Person& operator=(const Person&) = default;
    Person& operator=(Person&&) = default;

    std::string baseRecord() const;

private:
    int id_ = 0;
    std::string name_;
    std::string phone_;
    std::string email_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Person& p) { return p.writeTo(os); }
};

class Client : public Person {
public:
    Client() = default;
    Client(int id, std::string name, std::string phone, std::string email, std::string bandName,
           double discountPercent);

    const std::string& getBandName() const { return bandName_; }
    double getDiscountPercent() const { return discountPercent_; }
    void setBandName(std::string band);
    void setDiscountPercent(double percent);  // 0..50

    PersonType type() const override { return PersonType::CLIENT; }
    std::string typeName() const override { return "Клиент"; }
    void printInfo(std::ostream& os) const override;
    double hourlyCost() const override { return 0.0; }
    std::string toRecord() const override;
    static Client fromFields(const std::vector<std::string>& f);

    // Лаб. 2: равенство по id, порядок по размеру скидки
    bool operator==(const Client& other) const { return getId() == other.getId(); }
    std::partial_ordering operator<=>(const Client& other) const {
        return discountPercent_ <=> other.discountPercent_;
    }


private:
    std::string bandName_;
    double discountPercent_ = 0.0;

private:
    std::istream& readFrom(std::istream& is);
    friend std::istream& operator>>(std::istream& is, Client& c) { return c.readFrom(is); }
};

class SoundEngineer : public Person {
public:
    static constexpr double kDefaultPayRatePerHour = 25.0;
    static constexpr double kDefaultPerTrackPercent = 40.0;
    static constexpr double kMaxPercent = 100.0;

    SoundEngineer() = default;
    SoundEngineer(int id, std::string name, std::string phone, std::string email, SkillSet skills,
                  double payRatePerHour, int experienceYears,
                  double perTrackPercent = kDefaultPerTrackPercent);

    const SkillSet& getSkills() const { return skills_; }
    bool hasSkill(Skill s) const { return skills_.has(s); }
    std::string skillsLabel() const { return skills_.label(); }
    double getPayRatePerHour() const { return payRatePerHour_; }    // оплата труда, BYN за час
    double getPerTrackPercent() const { return perTrackPercent_; }  // процент от цены услуги «за трек»
    int getExperienceYears() const { return experienceYears_; }
    void setSkills(SkillSet skills);              // не пустой набор
    void setPayRatePerHour(double rate);          // > 0
    void setPerTrackPercent(double percent);      // 0..100
    void setExperienceYears(int years);           // >= 0

    PersonType type() const override { return PersonType::ENGINEER; }
    std::string typeName() const override { return "Звукорежиссёр"; }
    void printInfo(std::ostream& os) const override;
    double hourlyCost() const override { return payRatePerHour_; }
    std::string toRecord() const override;
    static SoundEngineer fromFields(const std::vector<std::string>& f);

private:
    SkillSet skills_;
    double payRatePerHour_ = kDefaultPayRatePerHour;
    double perTrackPercent_ = kDefaultPerTrackPercent;
    int experienceYears_ = 0;

private:
    std::istream& readFrom(std::istream& is);
    friend std::istream& operator>>(std::istream& is, SoundEngineer& e) { return e.readFrom(is); }
};

class Producer : public Person {
public:
    Producer() = default;
    Producer(int id, std::string name, std::string phone, std::string email, std::string genreFocus,
             double hourlyRate);

    const std::string& getGenreFocus() const { return genreFocus_; }
    double getHourlyRate() const { return hourlyRate_; }
    void setGenreFocus(std::string g);
    void setHourlyRate(double rate);  // >= 0

    PersonType type() const override { return PersonType::PRODUCER; }
    std::string typeName() const override { return "Продюсер"; }
    void printInfo(std::ostream& os) const override;
    double hourlyCost() const override { return hourlyRate_; }
    std::string toRecord() const override;
    static Producer fromFields(const std::vector<std::string>& f);

private:
    std::string genreFocus_;
    double hourlyRate_ = 0.0;

private:
    std::istream& readFrom(std::istream& is);
    friend std::istream& operator>>(std::istream& is, Producer& p) { return p.readFrom(is); }
};

