#include "Config.hpp"
#include "main_pipeline.hpp"
#include <cstdlib>
#include <lyra/lyra.hpp>

int main(int argc, char* argv[])
{
	int exitCode = EXIT_SUCCESS;
	auto optConfig = parseConfig(argc, argv, exitCode);
	if (!optConfig) return exitCode;
	auto& config = *optConfig;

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
		configSavedConfig(config, savedConfig);
		writeSavedConfig(config.bGlobal, savedConfig);
		return EXIT_SUCCESS;
	}

	if (config.command == ECommandType::Sync)
	{
		sync(config, savedConfig);
		return EXIT_SUCCESS;
	}

	return EXIT_SUCCESS;
}
