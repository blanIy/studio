#include "Skills.h"

#include "Exceptions.h"

namespace {
constexpr unsigned kAllBitsMask = 15U;

unsigned bitOf(Skill s) {
    return static_cast<unsigned>(s);
}
}  // namespace

std::string skillLabel(Skill s) {
    switch (s) {
    case Skill::RECORDING: return "запись";
    case Skill::MIXING: return "сведение и мастеринг";
    case Skill::LYRICS: return "тексты";
    case Skill::BEATS: return "биты";
    }
    return "неизвестное умение";
}

SkillSet::SkillSet(std::initializer_list<Skill> skills) {
    for (Skill s : skills) add(s);
}

SkillSet SkillSet::fromBits(unsigned bits) {
    if ((bits & ~kAllBitsMask) != 0U) throw ValidationException("набор умений содержит неизвестные флаги");
    SkillSet set;
    set.bits_ = bits;
    return set;
}

bool SkillSet::has(Skill s) const {
    return (bits_ & bitOf(s)) != 0U;
}

void SkillSet::add(Skill s) {
    bits_ |= bitOf(s);
}

void SkillSet::remove(Skill s) {
    bits_ &= ~bitOf(s);
}

std::string SkillSet::label() const {
    std::string out;
    for (Skill s : kAllSkills) {
        if (!has(s)) continue;
        if (!out.empty()) out += ", ";
        out += skillLabel(s);
    }
    return out.empty() ? "нет" : out;
}
