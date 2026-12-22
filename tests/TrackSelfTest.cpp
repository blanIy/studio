#include <array>
#include <cassert>
#include "TestAssertions.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "AuthService.h"
#include "DateTime.h"
#include "Exceptions.h"
#include "Permissions.h"
#include "Person.h"
#include "Project.h"
#include "Session.h"
#include "Storage.h"
#include "Studio.h"
#include "StudioRoom.h"
#include "Track.h"
#include "TrackService.h"
#include "WavInfo.h"

namespace {

    using testsupport::expectThrows;

    void writeU32LE(std::ofstream& out, std::uint32_t v) {
        const std::array<char, 4> bytes = {{
            static_cast<char>(v & 0xFFU),
            static_cast<char>((v >> 8U) & 0xFFU),
            static_cast<char>((v >> 16U) & 0xFFU),
            static_cast<char>((v >> 24U) & 0xFFU)
        }};
        out.write(bytes.data(), 4);
    }

    void writeU16LE(std::ofstream& out, std::uint16_t v) {
        const std::array<char, 2> bytes = {{
            static_cast<char>(v & 0xFFU),
            static_cast<char>((v >> 8U) & 0xFFU)
        }};
        out.write(bytes.data(), 2);
    }

    void createTestWav(const std::filesystem::path& path, std::uint32_t sampleRate = 8000, int seconds = 1) {
        const std::uint16_t numChannels = 1;
        const std::uint16_t bitsPerSample = 16;
        const std::uint32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8U);
        const std::uint16_t blockAlign = numChannels * (bitsPerSample / 8U);
        const std::uint32_t dataSize = byteRate * static_cast<std::uint32_t>(seconds);
        const std::uint32_t riffSize = 36U + dataSize;

        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        assert(out.is_open());
        out.write("RIFF", 4);
        writeU32LE(out, riffSize);
        out.write("WAVE", 4);

        out.write("fmt ", 4);
        writeU32LE(out, 16U);
        writeU16LE(out, 1U);
        writeU16LE(out, numChannels);
        writeU32LE(out, sampleRate);
        writeU32LE(out, byteRate);
        writeU16LE(out, blockAlign);
        writeU16LE(out, bitsPerSample);

        out.write("data", 4);
        writeU32LE(out, dataSize);
        std::vector<char> silence(dataSize, 0);
        out.write(silence.data(), static_cast<std::streamsize>(silence.size()));
        out.close();
    }

    void testTrackValidationAndWav() {
        const DateTime now(2026, 12, 3, 12, 0);

        expectThrows<ValidationException>([&now] {
            Track(0, TrackOwnership{1, 1}, "", TrackVersion::DEMO, "1/a.wav", TrackTiming{10, now});
            });
        expectThrows<ValidationException>([&now] {
            Track(0, TrackOwnership{1, 1}, "Virus", TrackVersion::DEMO, "1/a.exe", TrackTiming{10, now});
            });
        expectThrows<ValidationException>([&now] {
            Track(0, TrackOwnership{1, 1}, "Traversal", TrackVersion::DEMO, "../secret.wav", TrackTiming{10, now});
            });
        expectThrows<ValidationException>([&now] {
            Track(0, TrackOwnership{1, 1}, "Absolute", TrackVersion::DEMO, "/abs/path.wav", TrackTiming{10, now});
            });
        expectThrows<ValidationException>([&now] {
            Track(0, TrackOwnership{1, 1}, "Backslash", TrackVersion::DEMO, "1\\a.wav", TrackTiming{10, now});
            });

        Track valid(1, TrackOwnership{2, 1}, "Demo Vocal", TrackVersion::DEMO, "2/1_Demo.wav", TrackTiming{187, now}, "черновик");
        assert(valid.formatDuration() == "3:07");

        const auto tmpDir = std::filesystem::current_path() / ".selftest_tmp" / "studio_wav_test";
        std::filesystem::remove_all(tmpDir);
        std::filesystem::create_directories(tmpDir);

        const auto wavFile = tmpDir / "sample.wav";
        createTestWav(wavFile, 8000, 1);
        const auto dur = wavDurationSeconds(wavFile);
        assert(dur.has_value() && *dur == 1);

        const auto brokenFile = tmpDir / "broken.wav";
        {
            std::ofstream bad(brokenFile, std::ios::binary | std::ios::trunc);
            bad.write("RIFF\x10\x00\x00\x00WAVEfmt ", 16);
        }
        assert(!wavDurationSeconds(brokenFile).has_value());

        std::filesystem::remove_all(tmpDir);
    }

    void testServicePermissionsAndPersistence() {
        const auto baseTmp = std::filesystem::current_path() / ".selftest_tmp" / "studio_track_selftest";
        std::filesystem::remove_all(baseTmp);
        const auto mediaDir = baseTmp / "media";
        const auto srcDir = baseTmp / "src";
        std::filesystem::create_directories(mediaDir);
        std::filesystem::create_directories(srcDir);

        Studio studio;
        AuthService auth(studio);
        TrackService trackSvc(studio, auth, mediaDir);
        const DateTime now(2026, 12, 3, 14, 0);

        auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        auth.login("admin", "Studio@2026", now);

        const int eng1 = studio.registerEngineer(SoundEngineer(0, "Сергей Волков", "+375291111111", "v@s.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{30.0, SoundEngineer::kDefaultPerTrackPercent}, 5));
        const int eng2 = studio.registerEngineer(SoundEngineer(0, "Мария Ким", "+375292222222", "k@s.by", SkillSet{Skill::RECORDING, Skill::MIXING}, EngineerRates{35.0, SoundEngineer::kDefaultPerTrackPercent}, 7));
        auth.createStaffAccount("volkov", "Eng1@2026", Role::ENGINEER, eng1);
        auth.createStaffAccount("kim_eng", "Eng2@2026", Role::ENGINEER, eng2);

        const int room1 = studio.registerRoom(StudioRoom(0, "Зал A", 40.0, 32.0));
        auth.logout();

        auth.registerClientAccount("artist1", "Client1@2026", "Client1@2026",
            Client(0, "Артист Один", "+375293333333", "a1@s.by", "Band 1", 0));
        auth.registerClientAccount("artist2", "Client2@2026", "Client2@2026",
            Client(0, "Артист Два", "+375294444444", "a2@s.by", "Band 2", 0));

        auth.login("admin", "Studio@2026", now);
        const int proj1 = studio.createProject(Project(0, 1, "Альбом 1", "рок"));
        studio.createProject(Project(0, 2, "Альбом 2", "поп"));

        SessionData sd;
        sd.clientId = 1;
        sd.engineerId = eng1;
        sd.roomId = room1;
        sd.projectId = proj1;
        sd.start = DateTime(2026, 12, 5, 10, 0);
        sd.durationHours = 2.0;
        studio.planSession(SessionType::RECORDING, sd, 4);

        const auto wavSrc = srcDir / "intro.wav";
        createTestWav(wavSrc, 8000, 1);

        const auto txtSrc = srcDir / "notes.txt";
        {
            std::ofstream tf(txtSrc);
            tf << "not audio";
        }

        expectThrows<ConstraintViolationException>([&trackSvc, &wavSrc, &proj1, &now] {
            trackSvc.importTrack(wavSrc, proj1, "Первый микс", TrackVersion::MIX, "", now);
            });
        assert(studio.tracks().empty());
        assert(!std::filesystem::exists(mediaDir / std::to_string(proj1)));

        const int tr1 = trackSvc.importTrack(wavSrc, proj1, "Интро Демо", TrackVersion::DEMO, "тест", now);
        assert(tr1 == 1);
        assert(studio.tracks().get(tr1).getDurationSeconds() == 1);
        assert(std::filesystem::exists(trackSvc.audioFilePath(tr1)));

        expectThrows<ConstraintViolationException>([&trackSvc, &wavSrc, &proj1, &now] {
            trackSvc.importTrack(wavSrc, proj1, "интро демо", TrackVersion::DEMO, "", now);
            });

        expectThrows<ValidationException>([&trackSvc, &txtSrc, &proj1, &now] {
            trackSvc.importTrack(txtSrc, proj1, "Текст", TrackVersion::DEMO, "", now);
            });
        assert(studio.tracks().size() == 1);

        expectThrows<ConstraintViolationException>([&studio, &proj1] {
            studio.removeProject(proj1);
            });

        auth.logout();

        auth.login("kim_eng", "Eng2@2026", now);
        expectThrows<PermissionDeniedException>([&trackSvc, &wavSrc, &proj1, &now] {
            trackSvc.importTrack(wavSrc, proj1, "Чужой трек", TrackVersion::DEMO, "", now);
            });
        expectThrows<PermissionDeniedException>([&trackSvc, &tr1] {
            trackSvc.audioFilePath(tr1);
            });
        assert(trackSvc.visibleTracks().empty());
        auth.logout();

        auth.login("volkov", "Eng1@2026", now);
        assert(trackSvc.visibleTracks().size() == 1);
        const int tr2 = trackSvc.importTrack(wavSrc, proj1, "Бэк-вокал", TrackVersion::DEMO, "", now);
        assert(tr2 == 2);
        trackSvc.deleteTrack(tr2);
        assert(studio.tracks().size() == 1);
        auth.logout();

        auth.login("artist1", "Client1@2026", now);
        assert(trackSvc.visibleTracks().size() == 1);
        assert(std::filesystem::exists(trackSvc.audioFilePath(tr1)));
        expectThrows<PermissionDeniedException>([&trackSvc, &wavSrc, &proj1, &now] {
            trackSvc.importTrack(wavSrc, proj1, "От клиента", TrackVersion::DEMO, "", now);
            });
        expectThrows<PermissionDeniedException>([&trackSvc, &tr1] {
            trackSvc.deleteTrack(tr1);
            });
        auth.logout();

        auth.login("artist2", "Client2@2026", now);
        assert(trackSvc.visibleTracks().empty());
        expectThrows<PermissionDeniedException>([&trackSvc, &tr1] {
            trackSvc.audioFilePath(tr1);
            });
        auth.logout();

        // Путь с ".." отвергается уже при создании записи (в том числе при чтении испорченного файла)
        expectThrows<ValidationException>([] {
            Track::fromFields({ "99", "2", "Обход", "DEMO", "../outside.wav", "1", "2026-12-03 14:00", "1", "" });
            });
        auth.login("admin", "Studio@2026", now);

        const auto dbFile = baseTmp / "studio_db.txt";
        Storage::save(studio, dbFile.string());

        Studio loaded;
        Storage::load(loaded, dbFile.string());
        assert(loaded.tracks().size() == 1);
        assert(loaded.tracks().get(tr1).getTitle() == "Интро Демо");

        std::filesystem::remove_all(baseTmp);
    }

}

int main() {
    testTrackValidationAndWav();
    testServicePermissionsAndPersistence();
    std::cout << "OK\n";
    return 0;
}