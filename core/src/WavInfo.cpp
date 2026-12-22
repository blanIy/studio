#include "WavInfo.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <system_error>

namespace {

    std::uint32_t readU32LE(const std::uint8_t* p) noexcept {
        return static_cast<std::uint32_t>(p[0]) |
            (static_cast<std::uint32_t>(p[1]) << 8U) |
            (static_cast<std::uint32_t>(p[2]) << 16U) |
            (static_cast<std::uint32_t>(p[3]) << 24U);
    }

    bool readRiffHeader(std::istream& in) {
    std::array<std::uint8_t, 12> riffHeader{};
    in.read(reinterpret_cast<char*>(riffHeader.data()), static_cast<std::streamsize>(riffHeader.size()));
    if (in.gcount() != 12) {
        return false;
    }
    if (std::memcmp(riffHeader.data(), "RIFF", 4) != 0 || std::memcmp(riffHeader.data() + 8, "WAVE", 4) != 0) {
        return false;
    }

        return true;
    }

    std::optional<std::array<std::uint8_t, 8>> readChunkHeader(std::istream& in) {
        std::array<std::uint8_t, 8> header{};
        in.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
        if (in.gcount() != 8) return std::nullopt;
        return header;
    }

    std::optional<std::uint32_t> readFormatChunk(std::istream& in, std::uint32_t chunkSize, std::uint64_t paddedSkip) {
        if (chunkSize < 16U) {
            return std::nullopt;
        }
        std::array<std::uint8_t, 16> fmtBody{};
        in.read(reinterpret_cast<char*>(fmtBody.data()), static_cast<std::streamsize>(fmtBody.size()));
        if (in.gcount() != 16) {
            return std::nullopt;
        }
        const std::uint32_t rate = readU32LE(fmtBody.data() + 8);
        if (rate == 0U) {
            return std::nullopt;
        }

        if (const std::uint64_t rem = paddedSkip - 16ULL; rem > 0ULL) {
            in.seekg(static_cast<std::streamoff>(rem), std::ios::cur);
            if (!in) return std::nullopt;
        }
        return rate;
    }

    std::optional<std::uint32_t> readDataChunk(std::istream& in, std::uint32_t chunkSize, std::uint64_t paddedSkip) {
        const std::streampos posBefore = in.tellg();
        in.seekg(0, std::ios::end);
        const std::streampos posEnd = in.tellg();
        if (posBefore == std::streampos(-1) || posEnd == std::streampos(-1) || posEnd < posBefore) {
            return std::nullopt;
        }
        if (const auto available = static_cast<std::uint64_t>(posEnd - posBefore); available < chunkSize) {
            return std::nullopt;
        }
        in.seekg(posBefore);
        if (!in) return std::nullopt;
        in.seekg(static_cast<std::streamoff>(paddedSkip), std::ios::cur);
        if (!in && !in.eof()) return std::nullopt;
        return chunkSize;
    }


}

std::optional<int> wavDurationSeconds(const std::filesystem::path& file) {
    if (std::error_code ec; !std::filesystem::is_regular_file(file, ec) || ec) {
        return std::nullopt;
    }

    std::ifstream in(file, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }

    if (!readRiffHeader(in)) return std::nullopt;

    std::optional<std::uint32_t> byteRate;
    std::optional<std::uint32_t> dataSize;

    while (in && (!byteRate.has_value() || !dataSize.has_value())) {
        const auto header = readChunkHeader(in);
        if (!header.has_value()) return std::nullopt;
        const auto& chunkHeader = *header;

        const std::uint32_t chunkSize = readU32LE(chunkHeader.data() + 4);
        const std::uint64_t paddedSkip = static_cast<std::uint64_t>(chunkSize) + (chunkSize & 1U);

        if (std::memcmp(chunkHeader.data(), "fmt ", 4) == 0) {
            byteRate = readFormatChunk(in, chunkSize, paddedSkip);
            if (!byteRate.has_value()) return std::nullopt;
        }
        else if (std::memcmp(chunkHeader.data(), "data", 4) == 0) {
            dataSize = readDataChunk(in, chunkSize, paddedSkip);
            if (!dataSize.has_value()) return std::nullopt;
        }
        else {
            in.seekg(static_cast<std::streamoff>(paddedSkip), std::ios::cur);
            if (!in) return std::nullopt;
        }
    }

    if (!byteRate.has_value() || !dataSize.has_value() || *byteRate == 0U) {
        return std::nullopt;
    }

    const auto num = static_cast<std::uint64_t>(*dataSize);
    const auto den = static_cast<std::uint64_t>(*byteRate);
    const std::uint64_t seconds = (num + den - 1ULL) / den;
    return static_cast<int>(seconds);
}