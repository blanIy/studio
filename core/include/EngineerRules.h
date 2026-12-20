#pragma once
#include <vector>

#include "Studio.h"

// Правила загрузки звукорежиссёра в одном месте: их используют Studio (canTakeSession, pickEngineer)
// и отчёт «Эффективность подбора», чтобы сравнение шло по тем же правилам.
struct DayStats {
    int sessions = 0;
    long long minutes = 0;   // суммарная длительность
    long long first = 0;     // начало первой сессии
    long long last = 0;      // конец последней
    long long presence() const { return sessions == 0 ? 0 : last - first; }
};

struct Candidate {
    int id = 0;
    long long increase = 0;  // прирост присутствия в студии за день
    long long load = 0;      // суммарная загрузка за день
};

DayStats dayStats(const std::vector<TimeSpan>& day);
// Жёсткие ограничения по сессиям инженера за один день: занятость, перерыв, 8 часов, 5 сессий
EngineerBlock checkEngineerDay(const std::vector<TimeSpan>& day, long long start, long long end);
// Прирост присутствия при добавлении интервала; у инженера без сессий в этот день максимальный штраф
long long presenceIncrease(const std::vector<TimeSpan>& day, long long start, long long end);
// Лексикографически: меньший прирост присутствия, затем меньшая загрузка, затем меньший id
bool isBetterCandidate(const Candidate& a, const Candidate& b);
