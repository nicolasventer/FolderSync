#pragma once

#include <cstdint>
#include <jwrap/jwrap.hpp>
#include <map>
#include <set>
#include <string>

enum class ESyncType : uint8_t
{
	AUTO,
	PARTIAL,
	MANUAL
};

JW_JSON_ENUM(ESyncType, AUTO, PARTIAL, MANUAL);

struct FolderData
{
	std::map<std::string, uint64_t> lastSyncTimeMap; // key is file relative path, value is last sync time
};

JW_JSON_OBJECT(FolderData, lastSyncTimeMap);

struct SavedConfig
{
	std::string editorCommand;
	std::string diffCommand;
	std::set<std::string> folderToSyncList;			 // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;			 // relative paths
	std::map<std::string, FolderData> folderDataMap; // key is folderToSync path, value is folder data
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, folderToSyncList, pathToIgnoreList, folderDataMap);
