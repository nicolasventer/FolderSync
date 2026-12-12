#pragma once

#include <string>
#include <vector>

struct ConfigConfig
{
	bool bShowHelp = false;
	bool bEdit = false;
	std::string editorCommand = "code";
	std::string diffCommand = "$editor --diff $1 $2";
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
	std::string command;
	ConfigConfig config;
	SyncConfig sync;
};
