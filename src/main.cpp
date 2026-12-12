#include "Config.hpp"
#include <iostream>
#include <lyra/lyra.hpp>

int main(int argc, char* argv[])
{
	Config config;

	lyra::group subcommands;
	subcommands.required();
	subcommands.require(1, 1);

	auto configCommand
		= lyra::command("config", [&](const lyra::group&) { config.command = "config"; }) | lyra::help(config.config.bShowHelp)
		| lyra::opt(config.config.bEdit, "edit")["-e"]["--edit"]("edit the config")
		| lyra::opt(config.config.editorCommand, "editor")["-c"]["--command"]("specify the editor (default: code)")
		| lyra::opt(config.config.diffCommand, "diff")["-d"]["--diff"]("specify the diff command (default: $editor --diff $1 $2)")
		| lyra::opt(config.config.folderToAddList, "folder-to-add")["-a"]["--add"]("add a folder to the config")
		| lyra::opt(config.config.folderToRemoveList, "folder-to-remove")["-r"]["--remove"]("remove a folder from the config")
		| lyra::opt(config.config.pathToIgnoreList, "path-to-ignore")["-i"]["--ignore"]("ignore a path from the config")
		| lyra::opt(config.config.pathToTrackList, "path-to-track")["-t"]["--track"]("track a path in the config");

	subcommands |= configCommand;

	auto syncCommand
		= lyra::command("sync", [&](const lyra::group&) { config.command = "sync"; }) | lyra::help(config.sync.bShowHelp)
		| lyra::opt(config.sync.bStatus, "status")["-s"]["--status"]("show the status of the sync")
		| lyra::opt(config.sync.bConfirm, "confirm")["-c"]["--confirm"]("confirm the sync")
		| lyra::opt(config.sync.bNonInteractive, "non-interactive")["-n"]["--non-interactive"]("non-interactive mode");

	subcommands |= syncCommand;

	auto cli = lyra::cli() | lyra::help(config.bShowHelp)
			 | lyra::opt(config.bGlobal, "global")["-g"]["--global"]("use and save the config in the home directory")
			 | subcommands;

	auto result = cli.parse({argc, argv});
	if (config.bShowHelp)
	{
		std::cout << cli;
		return 0;
	}
	if (config.config.bShowHelp)
	{
		std::cout << configCommand;
		return 0;
	}
	if (config.sync.bShowHelp)
	{
		std::cout << syncCommand;
		return 0;
	}
	if (!result)
	{
		std::cerr << "Error in command line: " << result.message() << std::endl;
		return 1;
	}

	return 0;
}
