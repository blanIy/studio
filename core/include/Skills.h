#pragma once
#include <array>
#include <initializer_list>
#include <string>

// Умения звукорежиссёра (битовые флаги). «Сведение» включает мастеринг.
enum class Skill : unsigned { RECORDING = 1U, MIXING = 2U, LYRICS = 4U, BEATS = 8U };

constexpr std::array<Skill, 4> kAllSkills{Skill::RECORDING, Skill::MIXING, Skill::LYRICS, Skill::BEATS};

std::string skillLabel(Skill s);

// Набор умений. Хранится одним числом (сумма флагов), так же записывается в файл.
class SkillSet {
public:
    SkillSet() = default;
    SkillSet(std::initializer_list<Skill> skills);

    static SkillSet fromBits(unsigned bits);  // ValidationException, если есть неизвестные флаги

    bool has(Skill s) const;
    void add(Skill s);
    void remove(Skill s);
    bool empty() const { return bits_ == 0U; }
    unsigned bits() const { return bits_; }
    std::string label() const;  // «запись, тексты»

    bool operator==(const SkillSet& other) const { return bits_ == other.bits_; }

private:
    unsigned bits_ = 0U;
};
