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
#include <set>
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

	auto editCommand = lyra::command("edit", [&](const lyra::group&) { config.command = ECommandType::Edit; })(
						   "open the config file in the editor")
					 | lyra::help(config.edit.bShowHelp)
					 | lyra::opt(config.edit.editorCommand, "editor")["-c"]["--command"]("editor used to open the config file")
					 | lyra::opt(config.edit.diffCommand, "diff")["-d"]["--diff"]("diff command");

	// cardinality (min, max); max 0 means unbounded
	auto configCommand
		= lyra::command("config", [&](const lyra::group&) { config.command = ECommandType::Config; })("update the saved config")
		| lyra::help(config.config.bShowHelp)
		| lyra::opt(config.config.editorCommand, "editor")["-c"]["--command"]("replace the saved editor command (default: code)")
		| lyra::opt(config.config.diffCommand, "diff")["-d"]["--diff"](
			"replace the saved diff command (default: $editor --diff $1 $2)")
		| lyra::opt(detail::getParseListFn(config.config.projectToAddList), "project")
			  .cardinality(0, 0)["-a"]["--add"]("add a project to the list of synced projects")
		| lyra::opt(detail::getParseListFn(config.config.projectToRemoveList), "project")
			  .cardinality(0, 0)["-r"]["--remove"]("remove a project from the list of synced projects")
		| lyra::opt(detail::getParseListFn(config.config.pathToIgnoreList), "path")
			  .cardinality(0, 0)["-i"]["--ignore"]("ignore a path inside a synced project, or fail if none contains it")
		| lyra::opt(detail::getParseListFn(config.config.pathToTrackList), "path")
			  .cardinality(0, 0)["-t"]["--track"]("stop ignoring a path inside a synced project, or fail if none contains it");

	lyra::group syncSubcommands;
	syncSubcommands.required();
	syncSubcommands.require(1, 1);

	auto syncRunCommand
		= lyra::command("run", [&](const lyra::group&) { config.sync.command = ESyncCommand::Run; })("sync the projects")
		| lyra::help(config.sync.run.bShowHelp)
		| lyra::opt(config.sync.run.bNonInteractive)["-n"]["--non-interactive"]("print every diff command, without prompts");

	auto syncStatusCommand = lyra::command("status", [&](const lyra::group&) { config.sync.command = ESyncCommand::Status; })(
								 "list files not yet synced")
						   | lyra::help(config.sync.status.bShowHelp);

	auto syncCreateCommand
		= lyra::command("create", [&](const lyra::group&) { config.sync.command = ESyncCommand::Create; })(
			  "create a project from the synced projects")
		| lyra::help(config.sync.create.bShowHelp)
		| lyra::arg(config.sync.create.projectPath, "path").required()("folder to create from the synced projects");

	auto syncResetCommand
		= lyra::command("reset", [&](const lyra::group&) { config.sync.command = ESyncCommand::Reset; })("clear lastSyncTimeMap")
		| lyra::help(config.sync.reset.bShowHelp);

	syncSubcommands |= syncRunCommand;
	syncSubcommands |= syncStatusCommand;
	syncSubcommands |= syncCreateCommand;
	syncSubcommands |= syncResetCommand;

	auto syncCommand
		= lyra::command("sync", [&](const lyra::group&) { config.command = ECommandType::Sync; })("sync the projects")
		| lyra::help(config.sync.bShowHelp) | syncSubcommands;

	subcommands |= editCommand;
	subcommands |= configCommand;
	subcommands |= syncCommand;

	auto cli = lyra::cli() | lyra::help(config.bShowHelp)
			 | lyra::opt(config.bLocal)["-l"]["--local"]("force the local config file, even when a global file exists")
			 | lyra::opt(config.cwd, "path")["-C"]["--cwd"]("force the local config file to the specified directory")
			 | lyra::opt(config.bGlobal)["-g"]["--global"]("force the global config file in the home directory") | subcommands;

	auto result = cli.parse({argc, argv});
	if (config.bShowHelp)
	{
		std::cout << cli;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.edit.bShowHelp)
	{
		std::cout << editCommand;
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
	if (config.sync.create.bShowHelp)
	{
		std::cout << syncCreateCommand;
		outExitCode = EXIT_SUCCESS;
		return std::nullopt;
	}
	if (config.sync.reset.bShowHelp)
	{
		std::cout << syncResetCommand;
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

std::filesystem::path resolveConfigPath(bool bLocal, bool& bGlobal)
{
	namespace fs = std::filesystem;

	fs::path globalConfigPath = getConfigPath(true);
	fs::path localConfigPath = getConfigPath(false);
	if (bGlobal) return globalConfigPath;
	if (bLocal || fs::exists(localConfigPath) || !fs::exists(globalConfigPath)) return localConfigPath;
	bGlobal = true;
	return globalConfigPath;
}

void editConfig(const Config& config)
{
	namespace fs = std::filesystem;

	bool bGlobal = config.bGlobal;
	const auto configPath = resolveConfigPath(config.bLocal, bGlobal);
	if (!fs::exists(configPath))
	{
		SavedConfig savedConfig;
		std::ofstream ofs(configPath);
		ofs << jw::stringify(jw::to_value(savedConfig), true);
		ofs.close();
		std::cout << configPath.filename().string() << " created " << fs::absolute(configPath).string() << std::endl;
	}
	const auto command = config.edit.editorCommand + " " + configPath.string();
	std::system(command.c_str()); // NOLINT(cert-env33-c)
}

std::optional<SavedConfig> readConfig(bool bLocal, bool& outbGlobal)
{
	namespace fs = std::filesystem;

	const fs::path configPath = resolveConfigPath(bLocal, outbGlobal);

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

bool configSavedConfig(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd)
{
	namespace fs = std::filesystem;

	if (!config.config.editorCommand.empty()) savedConfig.editorCommand = config.config.editorCommand;
	if (savedConfig.editorCommand.empty()) savedConfig.editorCommand = DEFAULT_EDITOR_COMMAND;
	if (!config.config.diffCommand.empty()) savedConfig.diffCommand = config.config.diffCommand;
	if (savedConfig.diffCommand.empty()) savedConfig.diffCommand = DEFAULT_DIFF_COMMAND;

	if (config.bGlobal)
	{
		std::set<std::string> normalizedProjects;
		for (const auto& project : savedConfig.projectToSyncList)
			normalizedProjects.insert(fs::path(project).lexically_normal().string());
		savedConfig.projectToSyncList = std::move(normalizedProjects);
	}

	auto getProject = [&](const std::string& pathStr) -> std::string
	{
		const auto path = fs::path(pathStr);
		const auto pathFromInitialCwd = path.is_absolute() ? path : initialCwd / path;
		return config.bGlobal ? fs::absolute(pathFromInitialCwd).lexically_normal().string()
							  : fs::relative(pathFromInitialCwd, fs::current_path()).string();
	};
	for (const auto& projectToAdd : config.config.projectToAddList)
		savedConfig.projectToSyncList.insert(getProject(projectToAdd));
	for (const auto& projectToRemove : config.config.projectToRemoveList)
		savedConfig.projectToSyncList.erase(getProject(projectToRemove));

	auto getPath = [&](const std::string& pathStr) -> std::string
	{
		const auto path = fs::path(pathStr);
		const auto absolutePathFromInitialCwd = fs::absolute(path.is_absolute() ? path : initialCwd / path).lexically_normal();
		for (const auto& project : savedConfig.projectToSyncList)
			if (utils::str::bStartWith(absolutePathFromInitialCwd.string(), project))
				return fs::relative(absolutePathFromInitialCwd, fs::path(project)).string();
		throw std::runtime_error("Path " + absolutePathFromInitialCwd.string() + " is not a child of any project in the config");
	};

	try
	{
		for (const auto& pathToIgnore : config.config.pathToIgnoreList)
			savedConfig.pathToIgnoreList.insert(getPath(pathToIgnore));
		for (const auto& pathToTrack : config.config.pathToTrackList) savedConfig.pathToIgnoreList.erase(getPath(pathToTrack));
	}
	catch (const std::exception& e)
	{
		std::cerr << "Failed to add paths to the config: " << e.what() << std::endl;
		return false;
	}
	return true;
}

void writeSavedConfig(const Config& config, const SavedConfig& savedConfig, bool bLog)
{
	namespace fs = std::filesystem;

	const auto configPath = getConfigPath(config.bGlobal);
	const bool bCreated = !fs::exists(configPath);
	std::ofstream ofs(configPath);
	ofs << jw::stringify(jw::to_value(savedConfig), true);
	ofs.close();
	if (!bLog) return;
	const auto fullPath = fs::absolute(configPath).string();
	const auto fileName = configPath.filename().string();
	std::cout << fileName << (bCreated ? " created " : " updated ") << fullPath << std::endl;
	if (!config.config.projectToAddList.empty() || !config.config.projectToRemoveList.empty())
	{
		std::cout << "sync project list:" << std::endl;
		for (const auto& project : savedConfig.projectToSyncList) std::cout << project << std::endl;
	}
	if (!config.config.pathToIgnoreList.empty() || !config.config.pathToTrackList.empty())
	{
		std::cout << "ignored folder list:" << std::endl;
		for (const auto& path : savedConfig.pathToIgnoreList) std::cout << path << std::endl;
	}
}
