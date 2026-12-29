#include "Config.hpp"
#include "logger/logger.h"
#include "main_pipeline.hpp"
#include "sync/sync_pipeline.hpp"
#include <cstdlib>
#include <filesystem>
#include <lyra/lyra.hpp>

int main(int argc, char* argv[])
{
	INIT_LOG_PATH_OFFSET();

	int exitCode = EXIT_SUCCESS;
	auto optConfig = parseConfig(argc, argv, exitCode);
	if (!optConfig) return exitCode;
	auto& config = *optConfig;

	const auto initialCwd = std::filesystem::current_path();
	if (!config.cwd.empty()) std::filesystem::current_path(config.cwd);

	if (config.command == ECommandType::Edit)
	{
		editConfig(config);
		return EXIT_SUCCESS;
	}

	auto optSavedConfig = readConfig(config.bLocal, config.bGlobal);
	if (!optSavedConfig) return EXIT_FAILURE;
	auto& savedConfig = *optSavedConfig;

	if (config.command == ECommandType::Config)
	{
		if (!configSavedConfig(config, savedConfig, initialCwd)) return EXIT_FAILURE;
		writeSavedConfig(config, savedConfig, true);
		return EXIT_SUCCESS;
	}

	if (config.command == ECommandType::Sync)
	{
		if (config.sync.command == ESyncCommand::Run) main_sync::run(config, savedConfig);
		else if (config.sync.command == ESyncCommand::Status) main_sync::status(config, savedConfig);
		else if (config.sync.command == ESyncCommand::Create)
		{
			if (!main_sync::create(config, savedConfig, initialCwd)) return EXIT_FAILURE;
		}
		else if (config.sync.command == ESyncCommand::Reset) main_sync::reset(config, savedConfig);
		return EXIT_SUCCESS;
	}

	return EXIT_SUCCESS;
}
