#include "sync_pipeline.hpp"
#include "Config.hpp"
#include "GlobMatcher.hpp"
#include "SavedConfig.hpp"
#include "utils/file.hpp"
#include "utils/str.hpp"
#include <filesystem>
#include <string>
#include <vector>

namespace sync
{
	namespace detail
	{
		namespace
		{
			struct GlobMatcherList
			{
				std::vector<GlobMatcher> ignoreList;
				std::vector<GlobMatcher> forceIncludeList;
			};
		} // namespace

		static bool isFileIgnored(const std::filesystem::path& file, const GlobMatcherList& globMatcherList)
		{
			for (const auto& forceIncludeGlobMatcher : globMatcherList.forceIncludeList)
				if (forceIncludeGlobMatcher.match(file)) return false;
			for (const auto& ignoreGlobMatcher : globMatcherList.ignoreList)
				if (ignoreGlobMatcher.match(file)) return true;
			return false;
		}

		static std::vector<std::filesystem::path> getFileList(
			const std::filesystem::path& folder, bool bOnlyGitIgnore, const GlobMatcherList& globMatcherList)
		{
			std::vector<std::filesystem::path> fileList;
			for (const auto& entry : std::filesystem::recursive_directory_iterator(folder))
			{
				if (!entry.is_regular_file()) continue;
				if (bOnlyGitIgnore && entry.path().filename() != ".gitignore") continue;
				if (isFileIgnored(entry.path(), globMatcherList)) continue;
				fileList.push_back(entry.path());
			}
			return fileList;
		}

		static void updateMatchersFromGitIgnore(const std::filesystem::path& gitIgnoreFile, GlobMatcherList& globMatcherList)
		{
			std::string gitIgnoreContent;
			if (!utils::file::tryReadFile(gitIgnoreFile, gitIgnoreContent)) return;
			const auto gitIgnoreDir = gitIgnoreFile.parent_path();
			for (const auto& line : utils::str::split(gitIgnoreContent, '\n'))
			{
				if (line.empty()) continue;
				std::string pattern(line);
				if (pattern.back() == '\r') pattern.pop_back();
				if (pattern.empty() || pattern[0] == '#') continue;

				const bool bNegate = pattern[0] == '!';
				if (bNegate) pattern.erase(0, 1);
				if (!pattern.empty() && pattern[0] == '/') pattern.erase(0, 1);
				// a negated folder is neither force-included nor ignored
				if (bNegate && (pattern.ends_with('/') || std::filesystem::is_directory(gitIgnoreDir / pattern))) continue;

				const GlobMatcher matcher(gitIgnoreDir / "**" / pattern);
				if (bNegate) globMatcherList.forceIncludeList.push_back(matcher);
				else globMatcherList.ignoreList.push_back(matcher);
			}
		}

		static void runFolder(const std::filesystem::path& folder,
			const std::vector<GlobMatcher>& commonIgnoreGlobMatcherList,
			const Config& config,
			SavedConfig& savedConfig)
		{
			GlobMatcherList globMatcherList = {.ignoreList = commonIgnoreGlobMatcherList, .forceIncludeList = {}};
			const auto gitIgnoreFileList = detail::getFileList(folder, true, globMatcherList);
			for (const auto& gitIgnoreFile : gitIgnoreFileList)
				detail::updateMatchersFromGitIgnore(gitIgnoreFile, globMatcherList);
			const auto fileList = detail::getFileList(folder, false, globMatcherList);
		}
	} // namespace detail

	void run(const Config& config, SavedConfig& savedConfig)
	{
		std::vector<GlobMatcher> commonIgnoreGlobMatcherList;
		commonIgnoreGlobMatcherList.reserve(savedConfig.pathToIgnoreList.size());
		for (const auto& pathToIgnore : savedConfig.pathToIgnoreList)
			commonIgnoreGlobMatcherList.push_back(GlobMatcher(pathToIgnore));
		for (const auto& folderToSync : savedConfig.folderToSyncList)
			detail::runFolder(folderToSync, commonIgnoreGlobMatcherList, config, savedConfig);
	}

	void status(const Config& config, const SavedConfig& savedConfig)
	{
		// TODO: implement sync::status
	}

	void confirm(const Config& config, SavedConfig& savedConfig)
	{
		// TODO: implement sync::confirm
	}
} // namespace sync
