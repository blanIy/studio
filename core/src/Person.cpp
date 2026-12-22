#include "Person.h"

#include <format>
#include <iostream>

#include "Exceptions.h"
#include "Utils.h"

Person::Person(int id, std::string name, std::string phone, std::string email) {
    setId(id);
    setName(std::move(name));
    setPhone(std::move(phone));
    setEmail(std::move(email));
}

void Person::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void Person::setName(std::string name) {
    name = util::trim(name);
    if (name.empty() || name.size() > 80) throw ValidationException("ФИО должно содержать от 1 до 80 символов");
    name_ = std::move(name);
}

void Person::setPhone(std::string phone) {
    phone = util::trim(phone);
    if (phone.size() < 5 || phone.size() > 20 || phone.find_first_not_of("+-() 0123456789") != std::string::npos)
        throw ValidationException("телефон должен содержать 5–20 символов (цифры, +, -, скобки)");
    phone_ = std::move(phone);
}

void Person::setEmail(std::string email) {
    email = util::trim(email);
    if (const auto at = email.find('@'); at == std::string::npos || at == 0 || email.find('.', at) == std::string::npos ||
        email.find(' ') != std::string::npos)
        throw ValidationException("email имеет неверный формат");
    email_ = std::move(email);
}

std::string Person::baseRecord() const {
    return std::to_string(id_) + "|" + util::escape(name_) + "|" + util::escape(phone_) + "|" +
           util::escape(email_);
}

std::ostream& Person::writeTo(std::ostream& os) const {
    const auto& p = *this;
    p.printInfo(os);
    return os;
}

namespace {
void requireSize(const std::vector<std::string>& f, std::size_t n, const char* what) {
    if (f.size() != n) throw ValidationException(std::format("запись «{}» должна содержать {} полей", what, std::to_string(n)));
}
}  

Client::Client(int id, std::string name, std::string phone, std::string email, std::string bandName,
               double discountPercent)
    : Person(id, std::move(name), std::move(phone), std::move(email)) {
    setBandName(std::move(bandName));
    setDiscountPercent(discountPercent);
}

void Client::setBandName(std::string band) {
    band = util::trim(band);
    if (band.empty()) throw ValidationException("название группы/артиста не может быть пустым");
    bandName_ = std::move(band);
}

void Client::setDiscountPercent(double percent) {
    if (percent < 0.0 || percent > 50.0) throw ValidationException("скидка должна быть в диапазоне 0–50%");
    discountPercent_ = percent;
}

void Client::printInfo(std::ostream& os) const {
    os << "[Клиент #" << getId() << "] " << getName() << " | " << getPhone() << " | " << getEmail()
       << " | группа: " << bandName_ << " | скидка: " << discountPercent_ << "%";
}

std::string Client::toRecord() const {
    return "CLIENT|" + baseRecord() + "|" + util::escape(bandName_) + "|" + util::num(discountPercent_);
}

Client Client::fromFields(const std::vector<std::string>& f) {
    requireSize(f, 6, "CLIENT");
    return Client(util::parseInt(f[0], "id"), f[1], f[2], f[3], f[4], util::parseDouble(f[5], "скидка"));
}

std::istream& Client::readFrom(std::istream& is) {
    auto& c = *this;
    Client tmp = c; 
    tmp.setName(util::readLine(is, "ФИО"));
    tmp.setPhone(util::readLine(is, "Телефон"));
    tmp.setEmail(util::readLine(is, "Email"));
    tmp.bandName_ = util::readLine(is, "Название группы/артиста");  
    if (tmp.bandName_.empty()) throw ValidationException("название группы/артиста не может быть пустым");
    tmp.setDiscountPercent(util::readDouble(is, "Персональная скидка, % (0-50)"));
    c = std::move(tmp);
    return is;
}

SoundEngineer::SoundEngineer(int id, std::string name, std::string phone, std::string email, SkillSet skills,
                             double payRatePerHour, int experienceYears, double perTrackPercent)
    : Person(id, std::move(name), std::move(phone), std::move(email)) {
    setSkills(skills);
    setPayRatePerHour(payRatePerHour);
    setPerTrackPercent(perTrackPercent);
    setExperienceYears(experienceYears);
}

void SoundEngineer::setSkills(SkillSet skills) {
    if (skills.empty()) throw ValidationException("у звукорежиссёра должно быть хотя бы одно умение");
    skills_ = skills;
}

void SoundEngineer::setPayRatePerHour(double rate) {
    if (rate <= 0.0) throw ValidationException("ставка оплаты должна быть положительной");
    payRatePerHour_ = rate;
}

void SoundEngineer::setPerTrackPercent(double percent) {
    if (percent < 0.0 || percent > kMaxPercent) throw ValidationException("процент за услугу должен быть в диапазоне 0–100%");
    perTrackPercent_ = percent;
}

void SoundEngineer::setExperienceYears(int years) {
    if (years < 0 || years > 60) throw ValidationException("стаж должен быть в диапазоне 0–60 лет");
    experienceYears_ = years;
}

void SoundEngineer::printInfo(std::ostream& os) const {
    os << "[Звукорежиссёр #" << getId() << "] " << getName() << " | " << getPhone() << " | " << getEmail()
       << " | умения: " << skills_.label() << " | ставка оплаты: " << util::formatMoney(payRatePerHour_)
       << "/ч | за трек: " << util::num(perTrackPercent_) << "% | стаж: " << experienceYears_ << " л.";
}

std::string SoundEngineer::toRecord() const {
    return "ENGINEER|" + baseRecord() + "|" + std::to_string(skills_.bits()) + "|" + util::num(payRatePerHour_) +
           "|" + util::num(perTrackPercent_) + "|" + std::to_string(experienceYears_);
}

SoundEngineer SoundEngineer::fromFields(const std::vector<std::string>& f) {
    requireSize(f, 8, "ENGINEER");
    const int bits = util::parseInt(f[4], "умения");
    if (bits < 0) throw ValidationException("набор умений не может быть отрицательным");
    return SoundEngineer(util::parseInt(f[0], "id"), f[1], f[2], f[3], SkillSet::fromBits(static_cast<unsigned>(bits)),
                         util::parseDouble(f[5], "ставка оплаты"), util::parseInt(f[7], "стаж"),
                         util::parseDouble(f[6], "процент за трек"));
}

std::istream& SoundEngineer::readFrom(std::istream& is) {
    auto& e = *this;
    SoundEngineer tmp = e;
    tmp.setName(util::readLine(is, "ФИО"));
    tmp.setPhone(util::readLine(is, "Телефон"));
    tmp.setEmail(util::readLine(is, "Email"));
    const int bits = util::readInt(is, "Умения (1 запись, 2 сведение, 4 тексты, 8 биты; сумма)");
    if (bits < 0) throw ValidationException("набор умений не может быть отрицательным");
    tmp.setSkills(SkillSet::fromBits(static_cast<unsigned>(bits)));
    tmp.setPayRatePerHour(util::readDouble(is, "Ставка оплаты, BYN/ч"));
    tmp.setPerTrackPercent(util::readDouble(is, "Процент за услугу «за трек», %"));
    tmp.setExperienceYears(util::readInt(is, "Стаж, лет"));
    e = std::move(tmp);
    return is;
}

Producer::Producer(int id, std::string name, std::string phone, std::string email, std::string genreFocus,
                   double hourlyRate)
    : Person(id, std::move(name), std::move(phone), std::move(email)) {
    setGenreFocus(std::move(genreFocus));
    setHourlyRate(hourlyRate);
}

void Producer::setGenreFocus(std::string g) {
    g = util::trim(g);
    if (g.empty()) throw ValidationException("жанровая специализация не может быть пустой");
    genreFocus_ = std::move(g);
}

void Producer::setHourlyRate(double rate) {
    if (rate < 0.0) throw ValidationException("ставка не может быть отрицательной");
    hourlyRate_ = rate;
}

void Producer::printInfo(std::ostream& os) const {
    os << "[Продюсер #" << getId() << "] " << getName() << " | " << getPhone() << " | " << getEmail()
       << " | жанр: " << genreFocus_ << " | ставка: " << util::formatMoney(hourlyRate_) << "/ч";
}

std::string Producer::toRecord() const {
    return "PRODUCER|" + baseRecord() + "|" + util::escape(genreFocus_) + "|" + util::num(hourlyRate_);
}

Producer Producer::fromFields(const std::vector<std::string>& f) {
    requireSize(f, 6, "PRODUCER");
    return Producer(util::parseInt(f[0], "id"), f[1], f[2], f[3], f[4], util::parseDouble(f[5], "ставка"));
}

std::istream& Producer::readFrom(std::istream& is) {
    auto& p = *this;
    Producer tmp = p;
    tmp.setName(util::readLine(is, "ФИО"));
    tmp.setPhone(util::readLine(is, "Телефон"));
    tmp.setEmail(util::readLine(is, "Email"));
    tmp.setGenreFocus(util::readLine(is, "Жанровая специализация"));
    tmp.setHourlyRate(util::readDouble(is, "Почасовая ставка, BYN (0 если нет)"));
    p = std::move(tmp);
    return is;
}
