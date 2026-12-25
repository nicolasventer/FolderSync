#pragma once

#include "utils/time.hpp"
#include <cstdint>
#include <jwrap/jwrap.hpp>
#include <map>
#include <optional>
#include <set>
#include <string>

struct SyncData
{
	uint64_t lastSyncTime = 0;
	std::set<std::string> projectList;
};

JW_JSON_OBJECT(SyncData, lastSyncTime, projectList);

struct SavedConfig
{
	std::string editorCommand;
	std::string diffCommand;
	std::set<std::string> projectToSyncList; // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;	 // relative paths
	// key is file relative path, value is last sync time and the projects that were synced
	std::map<std::string, SyncData> lastSyncTimeMap;

	// missing path returns nullptr
	const SyncData* findSyncData(const std::string& relativePath) const
	{
		const auto pathIt = lastSyncTimeMap.find(relativePath);
		if (pathIt == lastSyncTimeMap.end()) return nullptr;
		return &pathIt->second;
	}

	// missing path, or project not in projectList, returns nullopt
	std::optional<uint64_t> findSyncTime(const std::string& relativePath, const std::string& project) const
	{
		const auto* syncData = findSyncData(relativePath);
		if (syncData == nullptr) return std::nullopt;
		if (!syncData->projectList.contains(project)) return std::nullopt;
		return syncData->lastSyncTime;
	}

	// writes lastSyncTimeMap for that relative path from the current time and projectList
	void setSyncTime(const std::string& relativePath, const std::set<std::string>& projectList)
	{
		lastSyncTimeMap[relativePath] = SyncData{.lastSyncTime = utils::time::nowEpochMs(), .projectList = projectList};
	}
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, projectToSyncList, pathToIgnoreList, lastSyncTimeMap);
