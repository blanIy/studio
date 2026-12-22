#include "Track.h"

#include <locale>
#include <format>
#include <algorithm>
#include <array>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>

#include "Exceptions.h"
#include "Utils.h"

namespace {

    std::string toLowerAscii(std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    bool hasAllowedAudioExtension(const std::string& path) {
        const auto dot = path.find_last_of('.');
        if (const auto slash = path.find_last_of('/'); dot == std::string::npos || (slash != std::string::npos && dot < slash)) {
            return false;
        }
        const std::string ext = toLowerAscii(std::string_view(path).substr(dot + 1));
        static constexpr std::array<std::string_view, 4> kAllowed = { "wav", "mp3", "flac", "ogg" };
        return std::ranges::find(kAllowed, ext) != kAllowed.end();
    }

    bool hasParentTraversalSegment(const std::string& path) {
        std::size_t start = 0;
        while (start <= path.size()) {
            const auto pos = path.find('/', start);
            if (const std::string_view seg = (pos == std::string::npos)
                ? std::string_view(path).substr(start)
                : std::string_view(path).substr(start, pos - start);
                seg == "..")
                return true;
            if (pos == std::string::npos) break;
            start = pos + 1;
        }
        return false;
    }

    void validateRelativeAudioPath(const std::string& path) {
        if (path.empty()) {
            throw ValidationException("относительный путь файла трека не может быть пустым");
        }
        if (path.find('\\') != std::string::npos) {
            throw ValidationException("путь файла трека не должен содержать обратные слэши");
        }
        if (path.front() == '/' || (path.size() >= 2 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':')) {
            throw ValidationException("путь файла трека должен быть относительным");
        }
        if (hasParentTraversalSegment(path)) {
            throw ValidationException("путь файла трека не должен содержать сегмент '..'");
        }
        if (!hasAllowedAudioExtension(path)) {
            throw ValidationException("недопустимое расширение аудиофайла (разрешены wav, mp3, flac, ogg)");
        }
    }

}

std::string toString(TrackVersion v) {
    switch (v) {
        using enum TrackVersion;
    case DEMO: return "DEMO";
    case MIX: return "MIX";
    case MASTER: return "MASTER";
    }
    return "?";
}

std::string versionLabel(TrackVersion v) {
    switch (v) {
        using enum TrackVersion;
    case DEMO: return "демо";
    case MIX: return "микс";
    case MASTER: return "мастер";
    }
    return "?";
}

TrackVersion trackVersionFromString(const std::string& s) {
    using enum TrackVersion;
    for (auto v : { DEMO, MIX, MASTER }) {
        if (toString(v) == s) return v;
    }
    throw ValidationException("неизвестная версия трека: " + s);
}

Track::Track(int id, TrackOwnership ownership, const std::string& title, TrackVersion version, const std::string& relativePath, TrackTiming timing, const std::string& note)
    : projectId_(ownership.projectId),
    title_(util::trim(title)),
    version_(version),
    relativePath_(util::trim(relativePath)),
    addedAt_(timing.addedAt),
    uploadedByUserId_(ownership.uploadedByUserId),
    note_(util::trim(note)) {
    setId(id);
    if (projectId_ <= 0) {
        throw ValidationException("у трека должен быть указан проект");
    }
    if (uploadedByUserId_ <= 0) {
        throw ValidationException("у трека должен быть указан загрузивший пользователь");
    }
    if (title_.empty() || title_.size() > 100) {
        throw ValidationException("название трека должно содержать от 1 до 100 символов");
    }
    validateRelativeAudioPath(relativePath_);
    setDuration(timing.durationSeconds);
    if (note_.size() > 500) {
        throw ValidationException("примечание к треку не должно превышать 500 символов");
    }
}

void Track::setId(int id) {
    if (id < 0) throw ValidationException("id не может быть отрицательным");
    id_ = id;
}

void Track::setDuration(int seconds) {
    if (seconds < 0 || seconds > 14400) {
        throw ValidationException("длительность трека должна быть от 0 до 14400 секунд");
    }
    durationSeconds_ = seconds;
}

std::string Track::formatDuration() const {
    const int mins = durationSeconds_ / 60;
    const int secs = durationSeconds_ % 60;
    return std::format(std::locale(), "{:L}:{:02L}", mins, secs);
}

std::string Track::toRecord() const {
    return util::buildRecord(
        "TRACK|",
        id_,
        "|",
        projectId_,
        "|",
        util::escape(title_),
        "|",
        toString(version_),
        "|",
        util::escape(relativePath_),
        "|",
        durationSeconds_,
        "|",
        addedAt_.toString(),
        "|",
        uploadedByUserId_,
        "|",
        util::escape(note_));
}

Track Track::fromFields(const std::vector<std::string>& f) {
    if (f.size() != 9) throw ValidationException("запись «TRACK» должна содержать 9 полей");
    return Track(util::parseInt(f[0], "id"), TrackOwnership{util::parseInt(f[1], "проект"), util::parseInt(f[7], "пользователь")}, f[2], trackVersionFromString(f[3]), f[4], TrackTiming{util::parseInt(f[5], "длительность"), DateTime::parse(f[6])}, f[8]);
}

std::ostream& Track::writeTo(std::ostream& os) const {
    const auto& t = *this;
    os << "[Трек #" << t.getId() << "] «" << t.getTitle() << "» | " << versionLabel(t.getVersion())
        << " | проект #" << t.getProjectId() << " | " << t.formatDuration() << " | " << t.getRelativePath();
    if (!t.getNote().empty()) {
        os << " | " << t.getNote();
    }
    return os;
}