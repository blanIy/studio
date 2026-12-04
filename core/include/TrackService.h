#pragma once
#include <filesystem>
#include <string>
#include <vector>

#include "AuthService.h"
#include "DateTime.h"
#include "Studio.h"
#include "Track.h"

class TrackService {
public:
    TrackService(Studio& studio, AuthService& auth, std::filesystem::path mediaDir);

    int importTrack(const std::filesystem::path& sourceFile,
        int projectId,
        const std::string& title,
        TrackVersion version,
        const std::string& note,
        const DateTime& now);

    void deleteTrack(int trackId);

    std::vector<const Track*> visibleTracks() const;
    std::vector<const Track*> visibleTracks(int projectId) const;

    std::filesystem::path audioFilePath(int trackId) const;
    void setTrackDuration(int trackId, int seconds);

private:
    const User& requireLoggedIn() const;
    bool canAccessProject(const User& user, int projectId) const;
    std::filesystem::path resolveSafePath(const std::string& relativePath) const;

    Studio& studio_;
    AuthService& auth_;
    std::filesystem::path mediaDir_;
};