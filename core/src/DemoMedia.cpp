#include "DemoMedia.h"

#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <system_error>

#include "OperationBoundary.h"
#include "Studio.h"
#include "WavInfo.h"

namespace {
struct AudioSeed {
    std::string_view clientLogin;
    std::string_view clientEmail;
    std::string_view file;
    std::string_view title;
    TrackVersion version;
};

constexpr std::array<AudioSeed, 7> kAudio{{
    {"ivan_petrov", "ivan@mail.by", "stage10_without_you_mix.wav", "Without You", TrackVersion::MIX},
    {"anna_sokolova", "anna@mail.by", "stage10_bez_tebya_mix.wav", "Без тебя", TrackVersion::MIX},
    {"artem_kuznetsov", "kuznetsov@mail.by", "stage10_lyubi_menya_mix.wav", "Люби меня", TrackVersion::MIX},
    {"alexey_gromov", "gromov@mail.by", "stage10_marionetka_master.wav", "Марионетка", TrackVersion::MASTER},
    {"polina_novikova", "novikova@mail.by", "stage10_pokazhi_master.wav", "Покажи", TrackVersion::MASTER},
    {"victoria_morozova", "morozova@mail.by", "stage10_sinyaki_na_shee_master.wav", "Синяки на шее", TrackVersion::MASTER},
    {"timur_akhmedov", "akhmedov@mail.by", "stage10_snova_mix.wav", "Снова", TrackVersion::MIX},
}};

const User* demoClient(const Studio& studio, const AudioSeed& audio) {
    const User* user = studio.queries().users().findIf([&audio](const User& candidate) {
        return candidate.getRole() == Role::CLIENT && candidate.getLogin() == audio.clientLogin;
    });
    if (!user) return nullptr;
    const Client* client = studio.queries().clients().find(user->getLinkedPersonId());
    return client && client->getEmail() == audio.clientEmail ? user : nullptr;
}

bool addAudio(Studio& studio, const AudioSeed& audio, const std::filesystem::path& mediaDirectory, int uploaderId) {
    const User* client = demoClient(studio, audio);
    if (!client) return false;
    const int clientId = client->getLinkedPersonId();
    const std::string relativePath = "demo_audio/" + std::string(audio.file);
    const auto fullPath = mediaDirectory / relativePath;
    if (std::error_code error; !std::filesystem::is_regular_file(fullPath, error) || error) return false;
    const auto seconds = wavDurationSeconds(fullPath);
    if (!seconds.has_value()) return false;

    // Dedicated demo projects leave existing orders, project stages and user tracks untouched.
    const std::string projectTitle = "Аудио: " + std::string(audio.title);
    const Project* existingProject = studio.queries().projects().findIf([clientId, &projectTitle](const Project& project) {
        return project.getClientId() == clientId && project.getTitle() == projectTitle;
    });
    int projectId = existingProject ? existingProject->getId() : 0;
    if (const Track* existingTrack = existingProject ? studio.queries().tracks().findIf([projectId, &audio](const Track& track) {
        return track.getProjectId() == projectId && track.getTitle() == audio.title && track.getVersion() == audio.version;
    }) : nullptr; existingTrack != nullptr) {
        const bool oldDate = existingTrack->getAddedAt() == DateTime(2000, 1, 1);
        if (const bool oldNote = existingTrack->getNote() == "Аудиоматериал из пользовательского набора Stage10";
            oldDate || oldNote) {
            Track repaired(existingTrack->getId(), TrackOwnership{projectId, existingTrack->getUploadedByUserId()},
                existingTrack->getTitle(), existingTrack->getVersion(), existingTrack->getRelativePath(),
                TrackTiming{existingTrack->getDurationSeconds(), oldDate ? DateTime::now() : existingTrack->getAddedAt()},
                oldNote ? "" : existingTrack->getNote());
            studio.queries().tracksMutable().get(repaired.getId()) = std::move(repaired);
        }
        return false;
    }
    if (!existingProject) {
        const ProjectStatus stage = audio.version == TrackVersion::MASTER ? ProjectStatus::MIXING : ProjectStatus::RECORDING;
        projectId = studio.people().createProject(Project(0, clientId, projectTitle, "демонстрация", stage));
    }
    studio.people().addTrack(Track(0, TrackOwnership{projectId, uploaderId}, std::string(audio.title), audio.version,
                         relativePath, TrackTiming{*seconds, DateTime::now()}, ""));
    return true;
}
}

int seedDemoMedia(Studio& studio, const std::filesystem::path& mediaDirectory) {
    const User* engineer = studio.queries().users().findIf([](const User& user) {
        return user.getLogin() == "maria_kim" && user.getRole() == Role::ENGINEER;
    });
    if (!engineer) return 0;
    const int uploaderId = engineer->getId();
    int added = 0;
    for (const auto& audio : kAudio) {
        operation::run([&studio, &audio, &mediaDirectory, uploaderId, &added]() {
            if (addAudio(studio, audio, mediaDirectory, uploaderId)) ++added;
        }, [](const std::exception& error) {
            std::fputs("Demo audio: ", stderr);
            std::fputs(error.what(), stderr);
            std::fputs("\n", stderr);
        });
    }
    return added;
}
