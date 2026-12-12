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

struct FileData
{
	uint64_t lastSyncTime;
	ESyncType syncType;
};

JW_JSON_OBJECT(FileData, lastSyncTime, syncType);

struct FolderData
{
	std::map<std::string, FileData> fileDataMap; // key is file relative path
};

JW_JSON_OBJECT(FolderData, fileDataMap);

struct SavedConfig
{
	std::string editorCommand;
	std::string diffCommand;
	std::set<std::string> folderToSyncList;			 // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;			 // relative paths
	std::map<std::string, FolderData> folderDataMap; // key is folder
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, folderToSyncList, pathToIgnoreList, folderDataMap);
