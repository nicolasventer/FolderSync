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
	std::set<std::string> projectToSyncList;		 // relative paths for local, global paths for global
	std::set<std::string> pathToIgnoreList;			 // relative paths
	std::map<std::string, uint64_t> lastSyncTimeMap; // key is file relative path, value is last sync time

	// missing path returns nullopt
	std::optional<uint64_t> findSyncTime(const std::string& relativePath) const
	{
		const auto it = lastSyncTimeMap.find(relativePath);
		if (it == lastSyncTimeMap.end()) return std::nullopt;
		return it->second;
	}

	// writes lastSyncTimeMap for that relative path only
	void setSyncTime(const std::string& relativePath, uint64_t timeMs) { lastSyncTimeMap[relativePath] = timeMs; }
};

JW_JSON_OBJECT(SavedConfig, editorCommand, diffCommand, projectToSyncList, pathToIgnoreList, lastSyncTimeMap);
