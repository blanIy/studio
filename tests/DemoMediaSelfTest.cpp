#include <source_location>
#include <array>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <set>
#include <string_view>

#include "AuthService.h"
#include "DemoData.h"
#include "DemoMedia.h"
#include "Storage.h"
#include "TrackService.h"
#include "WavInfo.h"

namespace {
const std::filesystem::path kMediaDirectory = std::filesystem::path(std::source_location::current().file_name()).parent_path().parent_path() / "demo-media";
constexpr std::array<std::string_view, 7> kClients{
    "ivan_petrov", "anna_sokolova", "artem_kuznetsov", "alexey_gromov",
    "polina_novikova", "victoria_morozova", "timur_akhmedov"
};

void checkAudioRecords(Studio& studio) {
    assert(studio.queries().tracks().size() == 7);
    std::set<int> owners;
    int masters = 0;
    for (const Track& track : studio.queries().tracks()) {
        const Project& project = studio.queries().projects().get(track.getProjectId());
        owners.insert(project.getClientId());
        const auto duration = wavDurationSeconds(kMediaDirectory / track.getRelativePath());
        assert(duration && *duration == track.getDurationSeconds());
        assert(*duration >= 114 && *duration <= 157);
        if (track.getVersion() == TrackVersion::MASTER) ++masters;
    }
    assert(owners.size() == kClients.size() && masters == 3);
    AuthService auth(studio);
    TrackService tracks(studio, auth, kMediaDirectory);
    for (const auto login : kClients) {
        auth.login(std::string(login), kDemoAccountSecret, studio.activity().currentTime());
        const auto visible = tracks.visibleTracks();
        assert(visible.size() == 1);
        const int projectId = visible.front()->getProjectId();
        assert(studio.queries().projects().get(projectId).getClientId() == auth.currentUser()->getLinkedPersonId());
        assert(std::filesystem::is_regular_file(tracks.audioFilePath(visible.front()->getId())));
        auth.logout();
    }
}

void checkDemoMedia() {
    Studio studio;
    assert(seedDemoMedia(studio, kMediaDirectory) == 0);
    seedDemoData(studio);
    seedDemoAccounts(studio);
    seedExtendedDemo(studio);
    const auto projectsBefore = studio.queries().projects().size();
    assert(seedDemoMedia(studio, kMediaDirectory / "missing") == 0);
    assert(studio.queries().projects().size() == projectsBefore);
    assert(seedDemoMedia(studio, kMediaDirectory) == 7);
    checkAudioRecords(studio);
    const Track original = *studio.queries().tracks().begin();
    studio.queries().tracksMutable().get(original.getId()) = Track(original.getId(),
        TrackOwnership{original.getProjectId(), original.getUploadedByUserId()}, original.getTitle(),
        original.getVersion(), original.getRelativePath(), TrackTiming{original.getDurationSeconds(), DateTime(2000, 1, 1)},
        "Аудиоматериал из пользовательского набора Stage10");
    assert(seedDemoMedia(studio, kMediaDirectory) == 0);
    const auto& repaired = studio.queries().tracks().get(original.getId());
    assert(repaired.getAddedAt().year() > 2000 && repaired.getNote().empty());

    assert(studio.queries().projects().size() == projectsBefore + 7);
    assert(seedDemoMedia(studio, kMediaDirectory) == 0);
    assert(studio.queries().projects().size() == projectsBefore + 7);

    const auto db = std::filesystem::current_path() / "demo_media_selftest.txt";
    Storage::save(studio, db);
    Studio loaded;
    Storage::load(loaded, db.string());
    assert(loaded.queries().tracks().size() == 7);
    assert(seedDemoMedia(loaded, kMediaDirectory) == 0);
    std::filesystem::remove(db);
}
}

int main() {
    checkDemoMedia();
    std::cout << "DemoMediaSelfTest: OK\n";
    return 0;
}
