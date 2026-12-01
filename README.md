# Информационная система студии звукозаписи (КП, тема 40)

C++20, консоль. Сборка: открыть папку в Visual Studio 2022 (CMake) -> Build, либо
`cmake -S . -B build && cmake --build build`. Данные: `studio_data.txt`, журнал: `studio.log`, отчёт: `report.txt`
(создаются рядом с exe). В меню пункт 9 загружает демо-данные.

| Лаб. | Где в коде |
|---|---|
| 1 Классы | `Client`, `SoundEngineer`, `Equipment`, `StudioRoom` (содержит набор оборудования), `Project`, `Invoice`; ограничения: скидка 0–50%, длительность 0.5–12 ч, часы работы 08–24, этапы проекта строго по порядку |
| 2 Операторы, friend | `Client`: `==` (по id), `<=>` (по скидке), `friend operator>>` (прямой доступ к `bandName_`); `operator<<` у всех; `StudioRoom::operator+=/-=` (оборудование); `Repository::operator+=/-=` |
| 3 Наследование | `Person` -> `Client`, `SoundEngineer`, `Producer`; `Session` -> `RecordingSession`, `MixingSession`, `MasteringSession`, `RehearsalSession` |
| 4 Полиморфизм | чисто виртуальные `type()`, `typeName()`, `complexityCoefficient()`, `param()`; виртуальные `surcharge()`, `calculateCost()`, `printInfo()`; `Repository<std::unique_ptr<Session>>`; `Studio::allPeople()` |
| 5 Шаблоны | `Repository<T>` (8 инстанцирований), `Algorithms.h`: `countIf`, `maxBy`, `minBy`, `mergeSort` |
| 6 Исключения | `Exceptions.h` — 9 классов; обработка по типам в `ConsoleUI.cpp::guarded` |
| 7 Файлы | `Storage`: save/load (атомарная запись, проверка ссылок и уникальности), журнал, отчёт |
| 8 STL | vector, map, unordered_map, set, deque; sort/find_if/count_if/minmax_element/max_element/for_each/copy_if и лямбды в `Studio.cpp` |

Собственные алгоритмы: `Studio::findFreeSlot`, `mergeSort`, проверка пересечений интервалов (`Session::overlaps`, `Studio::checkAvailability`), перевод даты в минуты (`DateTime.cpp`).
