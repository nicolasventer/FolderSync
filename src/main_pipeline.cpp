#include "main_pipeline.hpp"
#include "Config.hpp"
#include "SavedConfig.hpp"
#include "jwrap/jwrap.hpp"
#include "utils/file.hpp"
#include "utils/str.hpp"
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <lyra/lyra.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace detail
{
	static std::filesystem::path getHomePath()
	{
		namespace fs = std::filesystem;
		fs::path homePath;
		if (const char* home = getenv("HOME")) homePath = fs::path(home);
		else if (const char* userProfile = getenv("USERPROFILE")) homePath = fs::path(userProfile);
		else throw std::runtime_error("Failed to get home path. Please set the HOME environment variable.");
		return homePath;
	}

	static auto getParseListFn(std::vector<std::string>& list)
	{
		return [&](const std::string& source)
		{
			const auto splitSource = utils::str::split(source, ',');
			for (const auto& item : splitSource)
				if (!item.empty()) list.emplace_back(item);
			return lyra::parser_result::ok(lyra::parser_result_type::matched);
		};
	}

} // namespace detail

std::optional<Config> parseConfig(int argc, char* argv[], int& outExitCode)
{
	Config config;

	lyra::group subcommands;
	subcommands.required();
	subcommands.require(1, 1);

	auto editCommand = lyra::command("edit", [&](const lyra::group&) { config.command = ECommandType::Edit; })("edit the config")
					 | lyra::help(config.edit.bShowHelp)
					 | lyra::opt(config.edit.editorCommand, "editor")["-c"]["--command"]("specify the editor")
					 | lyra::opt(config.edit.diffCommand, "diff")["-d"]["--diff"]("specify the diff command");

	// cardinality (min, max); max 0 means unbounded
	auto configCommand
		= lyra::command("config", [&](const lyra::group&) { config.command = ECommandType::Config; })("config the sync")
		| lyra::help(config.config.bShowHelp)
		| lyra::opt(config.config.editorCommand, "editor")["-c"]["--command"]("specify the editor")
		| lyra::opt(config.config.diffCommand, "diff")["-d"]["--diff"]("specify the diff command")
		| lyra::opt(detail::getParseListFn(config.config.folderToAddList), "folder-to-add")
			  .cardinality(0, 0)["-a"]["--add"]("add a folder to the config")
		| lyra::opt(detail::getParseListFn(config.config.folderToRemoveList), "folder-to-remove")
			  .cardinality(0, 0)["-r"]["--remove"]("remove a folder from the config")
		| lyra::opt(detail::getParseListFn(config.config.pathToIgnoreList), "path-to-ignore")
			  .cardinality(0, 0)["-i"]["--ignore"]("ignore a path from the config")
		| lyra::opt(detail::getParseListFn(config.config.pathToTrackList), "path-to-track")
			  .cardinality(0, 0)["-t"]["--track"]("track a path in the config");

	lyra::group syncSubcommands;
	syncSubcommands.required();
	syncSubcommands.require(1, 1);

	auto syncRunCommand
		= lyra::command("run", [&](const lyra::group&) { config.sync.command = ESyncCommand::Run; })("run the sync")
		| lyra::help(config.sync.run.bShowHelp)
		| lyra::opt(config.sync.run.bNonInteractive)["-n"]["--non-interactive"]("non-interactive mode");

	auto syncStatusCommand = lyra::command("status", [&](const lyra::group&) { config.sync.command = ESyncCommand::Status; })(
								 "show the status of the sync")
						   | lyra::help(config.sync.status.bShowHelp);

	auto syncConfirmCommand
		= lyra::command("confirm", [&](const lyra::group&) { config.sync.command = ESyncCommand::Confirm; })("confirm the sync")
		| lyra::help(config.sync.confirm.bShowHelp);

	syncSubcommands |= syncRunCommand;
	syncSubcommands |= syncStatusCommand;
	syncSubcommands |= syncConfirmCommand;

	auto syncCommand = lyra::command("sync", [&](const lyra::group&) { config.command = ECommandType::Sync; })("sync the folders")
					 | lyra::help(config.sync.bShowHelp) | syncSubcommands;

	subcommands |= editCommand;
	subcommands |= configCommand;
	subcommands |= syncCommand;

	auto cli = lyra::cli() | lyra::help(config.bShowHelp)
			 | lyra::opt(config.bLocal)["-l"]["--local"]("force the local config file, even when a global file exists")
			 | lyra::opt(config.cwd, "path")["-C"]["--cwd"]("force the local config file in this directory")
			 | lyra::opt(config.bGlobal)["-g"]["--global"]("use and save the config in the home directory") | subcommands;

	auto result = cli.parse({argc, argv});
	if (config.bShowHelp)
	{
		std::cout << cli;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.config.bShowHelp)
	{
		std::cout << configCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.sync.run.bShowHelp)
	{
		std::cout << syncRunCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.sync.status.bShowHelp)
	{
		std::cout << syncStatusCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.sync.confirm.bShowHelp)
	{
		std::cout << syncConfirmCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.sync.bShowHelp)
	{
		std::cout << syncCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (!result)
	{
		std::cerr << "Error in command line: " << result.message() << std::endl;
		outExitCode = EXIT_FAILURE;
		return std::nullopt;
	}
	if ((config.bLocal || !config.cwd.empty()) && config.bGlobal)
	{
		std::cerr << "Error: cannot use both local and global config files" << std::endl;
		outExitCode = EXIT_FAILURE;
		return std::nullopt;
	}

	return config;
}

std::filesystem::path getConfigPath(bool bGlobal)
{
	static constexpr const char* CONFIG_FILE_NAME = ".folder_sync_config.json";

	namespace fs = std::filesystem;

	static const fs::path HOME_PATH = detail::getHomePath();

	const fs::path globalConfigPath = HOME_PATH / CONFIG_FILE_NAME;
	const fs::path localConfigPath = fs::current_path() / CONFIG_FILE_NAME;
	return bGlobal ? globalConfigPath : localConfigPath;
}

void editConfig(const Config& config)
{
	namespace fs = std::filesystem;

	const auto configPath = getConfigPath(config.bGlobal);
	if (!fs::exists(configPath))
	{
		SavedConfig savedConfig;
		std::ofstream ofs(configPath);
		ofs << jw::stringify(jw::to_value(savedConfig), true);
		ofs.close();
	}
	const auto command = config.edit.editorCommand + " " + configPath.string();
	std::system(command.c_str()); // NOLINT(cert-env33-c)
}

std::optional<SavedConfig> readConfig(bool bLocal, bool& outbGlobal)
{
	namespace fs = std::filesystem;

	const fs::path globalConfigPath = getConfigPath(true);
	const fs::path localConfigPath = getConfigPath(false);
	fs::path configPath = bLocal || !outbGlobal ? localConfigPath : globalConfigPath;
	if (!fs::exists(configPath) && !bLocal && fs::exists(globalConfigPath))
	{
		configPath = globalConfigPath;
		outbGlobal = true;
	}

	SavedConfig savedConfig;
	if (fs::exists(configPath))
	{
		std::string content;
		if (!utils::file::tryReadFile(configPath, content))
		{
			std::cerr << "Failed to read config file: " << configPath << std::endl;
			return std::nullopt;
		}
		try
		{
			const auto savedConfigJson = jw::parse(content);
			jw::override_from_json(savedConfig, savedConfigJson);
		}
		catch (const std::exception& e)
		{
			std::cerr << "Failed to parse config file: " << e.what() << std::endl;
			return std::nullopt;
		}
	}

	return savedConfig;
}

void configSavedConfig(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd)
{
	namespace fs = std::filesystem;

	if (!config.config.editorCommand.empty()) savedConfig.editorCommand = config.config.editorCommand;
	if (savedConfig.editorCommand.empty()) savedConfig.editorCommand = DEFAULT_EDITOR_COMMAND;
	if (!config.config.diffCommand.empty()) savedConfig.diffCommand = config.config.diffCommand;
	if (savedConfig.diffCommand.empty()) savedConfig.diffCommand = DEFAULT_DIFF_COMMAND;

	auto getPath = [&](const std::string& path) -> std::string
	{
		const auto pathFromInitialCwd = fs::path(path).is_absolute() ? path : initialCwd / path;
		return config.bGlobal ? fs::absolute(pathFromInitialCwd).string()
							  : fs::relative(pathFromInitialCwd, fs::current_path()).string();
	};
	for (const auto& folderToAdd : config.config.folderToAddList) savedConfig.folderToSyncList.insert(getPath(folderToAdd));
	for (const auto& folderToRemove : config.config.folderToRemoveList)
		savedConfig.folderToSyncList.erase(getPath(folderToRemove));
	for (const auto& pathToIgnore : config.config.pathToIgnoreList) savedConfig.pathToIgnoreList.insert(getPath(pathToIgnore));
	for (const auto& pathToTrack : config.config.pathToTrackList) savedConfig.pathToIgnoreList.erase(getPath(pathToTrack));
}

void writeSavedConfig(bool bGlobal, const SavedConfig& savedConfig)
{
	const auto configPath = getConfigPath(bGlobal);
	std::ofstream ofs(configPath);
	ofs << jw::stringify(jw::to_value(savedConfig), true);
	ofs.close();
}

void sync(const Config& config, SavedConfig& savedConfig)
{
	namespace fs = std::filesystem;

	// TODO: implement
}