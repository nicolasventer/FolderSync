#pragma once

#include <cstdint>
#include <jwrap/jwrap.hpp>
#include <map>
#include <optional>
#include <set>
#include <string>

struct SavedConfig
{
	std::string editorCommand;
	std::string diffCommand;
	std::set<std::string> projectToSyncList; // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;	 // relative paths
	// first key is file relative path, second key is project, value is last sync time
	std::map<std::string, std::map<std::string, uint64_t>> lastSyncTimeMap;

	// missing path or project returns nullopt
	std::optional<uint64_t> findSyncTime(const std::string& relativePath, const std::string& project) const
	{
		const auto pathIt = lastSyncTimeMap.find(relativePath);
		if (pathIt == lastSyncTimeMap.end()) return std::nullopt;
		const auto projectIt = pathIt->second.find(project);
		if (projectIt == pathIt->second.end()) return std::nullopt;
		return projectIt->second;
	}

	// writes lastSyncTimeMap for that relative path and project only
	void setSyncTime(const std::string& relativePath, const std::string& project, uint64_t timeMs)
	{
		lastSyncTimeMap[relativePath][project] = timeMs;
	}
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, projectToSyncList, pathToIgnoreList, lastSyncTimeMap);
