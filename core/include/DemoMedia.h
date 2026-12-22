#pragma once
#include <filesystem>

class Studio;

// Add bundled audio only for the existing demonstration accounts. Repeated calls add no duplicates.
int seedDemoMedia(Studio& studio, const std::filesystem::path& mediaDirectory);
