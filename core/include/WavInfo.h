#pragma once
#include <filesystem>
#include <optional>

std::optional<int> wavDurationSeconds(const std::filesystem::path& file);