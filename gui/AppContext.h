#pragma once
#include <filesystem>
#include <string>

#include <QDateTime>
#include <QString>

#include "AuthService.h"
#include "DateTime.h"
#include "Studio.h"
#include "TrackService.h"

class AppContext {
public:
    static constexpr const char* kDefaultDataFileName = "studio_data.txt";
    static constexpr const char* kDefaultLogFileName = "studio.log";
    static constexpr const char* kDefaultMediaDirName = "media";

    explicit AppContext(const std::filesystem::path& baseDir);

    bool dataFileExists() const;
    void load();
    void resetEmpty();
    void save() const;
    bool saveQuietly() const noexcept;
    QString backupDataFile();

    DateTime now() const;
    static DateTime toCoreDateTime(const QDateTime& qdt);
    static QDateTime toQDateTime(const DateTime& dt);

    Studio& studio() noexcept { return studio_; }
    const Studio& studio() const noexcept { return studio_; }

    AuthService& auth() noexcept { return auth_; }
    const AuthService& auth() const noexcept { return auth_; }

    TrackService& tracks() noexcept { return tracks_; }
    const TrackService& tracks() const noexcept { return tracks_; }

    QString dataFilePath() const;
    QString currentUserDisplayName() const;

private:
    std::filesystem::path dataFilePath_;
    std::filesystem::path logFilePath_;
    Studio studio_;
    AuthService auth_;
    TrackService tracks_;
};