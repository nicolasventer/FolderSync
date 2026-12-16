#pragma once

#include "Config.hpp"
#include "SavedConfig.hpp"

namespace main_sync
{
	void run(const Config& config, SavedConfig& savedConfig);

	void status(const Config& config, const SavedConfig& savedConfig);

	void confirm(const Config& config, SavedConfig& savedConfig);
} // namespace main_sync
