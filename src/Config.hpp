#pragma once

#include <cstdint>
#include <string>
#include <vector>

static constexpr const char* DEFAULT_EDITOR_COMMAND = "code";
static constexpr const char* DEFAULT_DIFF_COMMAND = "$editor --diff $1 $2";

enum class ECommandType : uint8_t
{
	Edit,
	Config,
	Sync,
};

struct EditConfig
{
	bool bShowHelp = false;
	std::string editorCommand = DEFAULT_EDITOR_COMMAND;
	std::string diffCommand = DEFAULT_DIFF_COMMAND;
};

struct ConfigConfig
{
	bool bShowHelp = false;
	std::string editorCommand;
	std::string diffCommand;
	std::vector<std::string> folderToAddList;
	std::vector<std::string> folderToRemoveList;
	std::vector<std::string> pathToIgnoreList;
	std::vector<std::string> pathToTrackList;
};

struct SyncConfig
{
	bool bShowHelp = false;
	bool bStatus = false;
	bool bConfirm = false;
	bool bNonInteractive = false;
};

struct Config
{
	bool bShowHelp = false;
	bool bGlobal = false;
	ECommandType command = ECommandType::Edit;
	EditConfig edit;
	ConfigConfig config;
	SyncConfig sync;
};
