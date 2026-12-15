#pragma once

#include <cstdint>
#include <jwrap/jwrap.hpp>
#include <map>
#include <set>
#include <string>

struct SavedConfig
{
	std::string editorCommand;
	std::string diffCommand;
	std::set<std::string> folderToSyncList;			 // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;			 // relative paths
	std::map<std::string, uint64_t> lastSyncTimeMap; // key is file relative path, value is last sync time
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, folderToSyncList, pathToIgnoreList, lastSyncTimeMap);
