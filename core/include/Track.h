#pragma once
#include <iosfwd>
#include <string>
#include <vector>

#include "DateTime.h"

enum class TrackVersion { DEMO, MIX, MASTER };

std::string toString(TrackVersion v);
std::string versionLabel(TrackVersion v);
TrackVersion trackVersionFromString(const std::string& s);

struct TrackOwnership { int projectId; int uploadedByUserId; };
struct TrackTiming { int durationSeconds; DateTime addedAt; };

class Track {
public:
    Track() = default;
    Track(int id, TrackOwnership ownership, const std::string& title, TrackVersion version, const std::string& relativePath, TrackTiming timing, const std::string& note = "");

    int getId() const { return id_; }
    int getProjectId() const { return projectId_; }
    const std::string& getTitle() const { return title_; }
    TrackVersion getVersion() const { return version_; }
    const std::string& getRelativePath() const { return relativePath_; }
    int getDurationSeconds() const { return durationSeconds_; }
    const DateTime& getAddedAt() const { return addedAt_; }
    int getUploadedByUserId() const { return uploadedByUserId_; }
    const std::string& getNote() const { return note_; }

    void setId(int id);
    void setDuration(int seconds);
    std::string formatDuration() const;

    std::string toRecord() const;
    static Track fromFields(const std::vector<std::string>& f);

    bool operator==(const Track& o) const { return id_ == o.id_; }

private:
    int id_ = 0;
    int projectId_ = 0;
    std::string title_;
    TrackVersion version_ = TrackVersion::DEMO;
    std::string relativePath_;
    int durationSeconds_ = 0;
    DateTime addedAt_;
    int uploadedByUserId_ = 0;
    std::string note_;

private:
    std::ostream& writeTo(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const Track& t) { return t.writeTo(os); }
};

