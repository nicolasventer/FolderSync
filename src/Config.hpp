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
	std::vector<std::string> projectToAddList;
	std::vector<std::string> projectToRemoveList;
	std::vector<std::string> pathToIgnoreList;
	std::vector<std::string> pathToTrackList;
};

enum class ESyncCommand : uint8_t
{
	Run,
	Status,
	Create,
	Reset,
};

struct SyncRunConfig
{
	bool bShowHelp = false;
	bool bNonInteractive = false;
};

struct SyncStatusConfig
{
	bool bShowHelp = false;
};

struct SyncCreateConfig
{
	bool bShowHelp = false;
	std::string projectPath;
};

struct SyncResetConfig
{
	bool bShowHelp = false;
};

struct SyncConfig
{
	bool bShowHelp = false;
	ESyncCommand command = ESyncCommand::Run;
	SyncRunConfig run;
	SyncStatusConfig status;
	SyncCreateConfig create;
	SyncResetConfig reset;
};

struct Config
{
	bool bShowHelp = false;
	bool bLocal = false;
	bool bGlobal = false;
	std::string cwd;
	ECommandType command = ECommandType::Edit;
	EditConfig edit;
	ConfigConfig config;
	SyncConfig sync;
};
