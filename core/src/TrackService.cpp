#include "TrackService.h"

#include <format>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <string_view>
#include <system_error>

#include "Algorithms.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Utils.h"
#include "WavInfo.h"

namespace {

    constexpr std::uintmax_t kMaxTrackBytes = 200ULL * 1024ULL * 1024ULL;

    std::string toLowerAscii(std::string_view s) {
        std::string out;
        out.reserve(s.size());
        for (unsigned char c : s) {
            out.push_back(static_cast<char>(std::tolower(c)));
        }
        return out;
    }

    std::string sanitizeFileStem(std::string_view title) {
        std::string out;
        out.reserve(title.size());
        for (unsigned char c : title) {
            if (std::isalnum(c) || c == '_' || c == '-') {
                out.push_back(static_cast<char>(c));
            }
            else {
                out.push_back('_');
            }
        }
        // Подряд идущие "_" (например, от кириллицы) схлопываем, края обрезаем
        std::string collapsed;
        for (char ch : out) {
            if (ch == '_' && !collapsed.empty() && collapsed.back() == '_') continue;
            collapsed.push_back(ch);
        }
        while (!collapsed.empty() && collapsed.back() == '_') collapsed.pop_back();
        while (!collapsed.empty() && collapsed.front() == '_') collapsed.erase(collapsed.begin());
        if (collapsed.empty()) collapsed = "track";
        return collapsed;
    }

    std::string normalizedAudioExtension(const std::filesystem::path& p) {
        std::string ext = p.extension().string();
        if (!ext.empty() && ext.front() == '.') {
            ext.erase(ext.begin());
        }
        ext = toLowerAscii(ext);
        if (static constexpr std::array<std::string_view, 4> kAllowed = { "wav", "mp3", "flac", "ogg" };
            std::ranges::find(kAllowed, ext) == kAllowed.end()) {
            throw ValidationException("неподдерживаемое расширение аудиофайла (разрешены wav, mp3, flac, ogg)");
        }
        return ext;
    }

}

TrackService::TrackService(Studio& studio, AuthService& auth, std::filesystem::path mediaDir)
    : studio_(studio), auth_(auth), mediaDir_(std::move(mediaDir)) {
}

const User& TrackService::requireLoggedIn() const {
    const User* u = auth_.currentUser();
    if (!u) {
        throw PermissionDeniedException("требуется авторизация");
    }
    return *u;
}

bool TrackService::canAccessProject(const User& user, int projectId) const {
    const Project& pr = studio_.queries().projects().get(projectId);
    switch (user.getRole()) {
        using enum Role;
    case ADMIN:
        return true;
    case CLIENT:
        return pr.getClientId() == user.getLinkedPersonId();
    case ENGINEER: {
        const int engId = user.getLinkedPersonId();
        return studio_.queries().sessions().findIf([&projectId, &engId](const std::unique_ptr<Session>& s) {
            return s->projectId() == projectId &&
                s->engineerId() == engId &&
                s->status() != SessionStatus::CANCELLED;
            }) != nullptr;
    }
    }
    return false;
}

std::filesystem::path TrackService::resolveSafePath(const std::string& relativePath) const {
    std::error_code ec;
    std::filesystem::create_directories(mediaDir_, ec);
    const std::filesystem::path base = std::filesystem::weakly_canonical(mediaDir_, ec);
    if (ec) {
        throw FileException("не удалось разрешить базовый каталог медиафайлов");
    }
    const std::filesystem::path target = std::filesystem::weakly_canonical(base / std::filesystem::path(relativePath), ec);
    if (ec) {
        throw FileException("некорректный путь к медиафайлу");
    }

    auto bIt = base.begin();
    auto tIt = target.begin();
    for (; bIt != base.end() && tIt != target.end(); ++bIt, ++tIt) {
        if (*bIt != *tIt) {
            throw PermissionDeniedException("попытка выхода за пределы каталога медиафайлов");
        }
    }
    if (bIt != base.end() || tIt == target.end()) {
        throw PermissionDeniedException("попытка выхода за пределы каталога медиафайлов");
    }
    return target;
}

int TrackService::importTrack(const std::filesystem::path& sourceFile,
    int projectId,
    const std::string& title,
    TrackVersion version,
    const std::string& note,
    const DateTime& now) {
    const User& user = requireLoggedIn();
    auth_.require(Permission::UploadTracks);
    if (!canAccessProject(user, projectId)) {
        throw PermissionDeniedException(std::format("нет доступа к проекту #{}", std::to_string(projectId)));
    }

    const std::string trimmedTitle = util::trim(title);
    if (trimmedTitle.empty() || trimmedTitle.size() > 100) {
        throw ValidationException("название трека должно содержать от 1 до 100 символов");
    }

    std::error_code ec;
    if (!std::filesystem::exists(sourceFile, ec) || ec) {
        throw FileException("исходный файл не найден");
    }
    if (!std::filesystem::is_regular_file(sourceFile, ec) || ec) {
        throw ValidationException("указанный путь не является обычным файлом");
    }

    const std::string ext = normalizedAudioExtension(sourceFile);
    const std::uintmax_t fileSize = std::filesystem::file_size(sourceFile, ec);
    if (ec) {
        throw FileException("не удалось определить размер исходного файла");
    }
    if (fileSize == 0ULL || fileSize > kMaxTrackBytes) {
        throw ValidationException("размер аудиофайла должен быть от 1 байта до 200 МБ");
    }

    const int futureId = studio_.queries().tracks().nextId();
    const std::string fileName = std::format("{}_{}.{}", std::to_string(futureId), sanitizeFileStem(trimmedTitle), ext);
    const std::string relPath = std::format("{}/{}", std::to_string(projectId), fileName);

    const std::filesystem::path destDir = mediaDir_ / std::to_string(projectId);
    const std::filesystem::path destFile = destDir / fileName;

    const bool dirExisted = std::filesystem::exists(destDir, ec);
    std::filesystem::create_directories(destDir, ec);
    if (ec) {
        throw FileException("не удалось создать каталог проекта для медиафайлов");
    }
    std::filesystem::copy_file(sourceFile, destFile, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) {
        std::error_code cleanupEc;
        if (!dirExisted) std::filesystem::remove(destDir, cleanupEc);  // убираем пустой каталог
        throw FileException("не удалось скопировать аудиофайл в хранилище студии");
    }

    try {
        int duration = 0;
        if (ext == "wav") {
            duration = wavDurationSeconds(destFile).value_or(0);
        }
        Track track(0, TrackOwnership{projectId, user.getId()}, trimmedTitle, version, relPath, TrackTiming{duration, now}, note);
        return studio_.people().addTrack(std::move(track));
    }
    catch (...) {
        std::error_code rmEc;
        std::filesystem::remove(destFile, rmEc);
        if (!dirExisted) std::filesystem::remove(destDir, rmEc);  // remove не трогает непустой каталог
        throw;
    }
}

void TrackService::deleteTrack(int trackId) {
    const User& user = requireLoggedIn();
    const Track& tr = studio_.queries().tracks().get(trackId);

    const bool allowedByPerm = can(user.getRole(), Permission::DeleteTracks);
    if (const bool allowedAsUploaderEngineer =
        (user.getRole() == Role::ENGINEER && tr.getUploadedByUserId() == user.getId());
        !allowedByPerm && !allowedAsUploaderEngineer) {
        throw PermissionDeniedException(std::format("удаление трека #{}", std::to_string(trackId)));
    }

    const std::filesystem::path fullPath = resolveSafePath(tr.getRelativePath());
    studio_.people().removeTrack(trackId);

    std::error_code ec;
    std::filesystem::remove(fullPath, ec);
}

std::vector<const Track*> TrackService::visibleTracks() const {
    const User& user = requireLoggedIn();
    if (!can(user.getRole(), Permission::ListenAllTracks) && !can(user.getRole(), Permission::ListenOwnTracks)) {
        throw PermissionDeniedException("просмотр списка треков");
    }

    std::vector<const Track*> result;
    for (const auto& t : studio_.queries().tracks()) {
        if (can(user.getRole(), Permission::ListenAllTracks) || canAccessProject(user, t.getProjectId())) {
            result.push_back(&t);
        }
    }

    mergeSort(result, [](const Track* a, const Track* b) {
        if (a->getProjectId() != b->getProjectId()) return a->getProjectId() < b->getProjectId();
        if (a->getAddedAt() != b->getAddedAt()) return a->getAddedAt() < b->getAddedAt();
        return a->getId() < b->getId();
        });
    return result;
}

std::vector<const Track*> TrackService::visibleTracks(int projectId) const {
    using enum Permission;
    const User& user = requireLoggedIn();
    if (!can(user.getRole(), ListenAllTracks) && !can(user.getRole(), ListenOwnTracks)) {
        throw PermissionDeniedException("просмотр треков проекта");
    }
    if (!can(user.getRole(), ListenAllTracks) && !canAccessProject(user, projectId)) {
        throw PermissionDeniedException(std::format("нет доступа к трекам проекта #{}", std::to_string(projectId)));
    }
    return studio_.queries().tracksOfProject(projectId);
}

std::filesystem::path TrackService::audioFilePath(int trackId) const {
    using enum Permission;
    const User& user = requireLoggedIn();
    if (!can(user.getRole(), ListenAllTracks) && !can(user.getRole(), ListenOwnTracks)) {
        throw PermissionDeniedException("прослушивание трека");
    }

    const Track& tr = studio_.queries().tracks().get(trackId);
    if (!can(user.getRole(), ListenAllTracks) && !canAccessProject(user, tr.getProjectId())) {
        throw PermissionDeniedException(std::format("нет доступа к треку #{}", std::to_string(trackId)));
    }

    const std::filesystem::path fullPath = resolveSafePath(tr.getRelativePath());
    if (std::error_code ec; !std::filesystem::exists(fullPath, ec) || !std::filesystem::is_regular_file(fullPath, ec) || ec) {
        throw FileException(std::format("аудиофайл трека #{} отсутствует на диске", std::to_string(trackId)));
    }
    return fullPath;
}

void TrackService::setTrackDuration(int trackId, int seconds) {
    const User& user = requireLoggedIn();
    auth_.require(Permission::UploadTracks);
    Track& tr = studio_.queries().tracksMutable().get(trackId);
    if (!canAccessProject(user, tr.getProjectId())) {
        throw PermissionDeniedException(std::format("нет доступа к проекту #{}", std::to_string(tr.getProjectId())));
    }
    tr.setDuration(seconds);
}