#include "Project.h"

#include <format>
#include <iostream>

#include "Exceptions.h"
#include "Utils.h"

std::string toString(ProjectStatus s) {
    switch (s) {
        using enum ProjectStatus;
        case DEMO: return "DEMO";
        case RECORDING: return "RECORDING";
        case MIXING: return "MIXING";
        case MASTERED: return "MASTERED";
    }
    return "?";
}

std::string statusLabel(ProjectStatus s) {
    switch (s) {
        using enum ProjectStatus;
        case DEMO: return "демо";
        case RECORDING: return "запись";
        case MIXING: return "сведение";
        case MASTERED: return "мастеринг завершён";
    }
    return "?";
}

ProjectStatus projectStatusFromString(const std::string& s) {
    using enum ProjectStatus;
    for (auto v : {DEMO, RECORDING, MIXING, MASTERED})
        if (toString(v) == s) return v;
    throw ValidationException("неизвестный статус проекта: " + s);
}

Project::Project(int id, int clientId, const std::string& title, const std::string& genre, ProjectStatus status)
    : clientId_(clientId), title_(util::trim(title)), genre_(util::trim(genre)), status_(status) {
    setId(id);
    if (clientId_ <= 0) throw ValidationException("у проекта должен быть клиент");
    if (title_.empty()) throw ValidationException("название проекта не может быть пустым");
    if (genre_.empty()) throw ValidationException("жанр проекта не может быть пустым");
}

void Project::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void Project::updateStatus(ProjectStatus next) {
    if (static_cast<int>(next) != static_cast<int>(status_) + 1)
        throw InvalidStatusTransitionException(statusLabel(status_), statusLabel(next));
    status_ = next;
}

std::string Project::toRecord() const {
    return util::buildRecord(
        "PROJECT|",
        id_,
        "|",
        clientId_,
        "|",
        util::escape(title_),
        "|",
        util::escape(genre_),
        "|",
        toString(status_));
}

Project Project::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 5) throw ValidationException("запись «PROJECT» должна содержать 5 полей");
    return Project(util::parseInt(f[0], "id"), util::parseInt(f[1], "клиент"), f[2], f[3],
                   projectStatusFromString(f[4]));
}

std::ostream& Project::writeTo(std::ostream& os) const {
    const auto& p = *this;
    return os << "[Проект #" << p.getId() << "] «" << p.getTitle() << "» | жанр: " << p.getGenre()
              << " | клиент #" << p.getClientId() << " | этап: " << statusLabel(p.getStatus());
}

std::istream& Project::readFrom(std::istream& is) {
    auto& p = *this;
    const int clientId = util::readInt(is, "ID клиента");
    const std::string title = util::readLine(is, "Название проекта");
    const std::string genre = util::readLine(is, "Жанр");
    p = Project(p.getId(), clientId, title, genre, ProjectStatus::DEMO);
    return is;
}
