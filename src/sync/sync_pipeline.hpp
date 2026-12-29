#pragma once

#include "Config.hpp"
#include "SavedConfig.hpp"
#include <filesystem>

namespace main_sync
{
	void run(const Config& config, SavedConfig& savedConfig);

	void status(const Config& config, const SavedConfig& savedConfig);

	bool create(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd);

	void reset(const Config& config, SavedConfig& savedConfig);
} // namespace main_sync
