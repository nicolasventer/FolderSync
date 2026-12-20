#include "sync_pipeline.hpp"
#include "Config.hpp"
#include "GlobMatcher.hpp"
#include "SavedConfig.hpp"
#include "keyboard/Keyboard.hpp"
#include "logger/logger.h"
#include "main_pipeline.hpp"
#include "utils/file.hpp"
#include "utils/str.hpp"
#include "utils/time.hpp"
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace main_sync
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

			struct FolderFile
			{
				std::string folder;
				std::optional<uint64_t> epochMs;
			};

			struct SyncCountTrack
			{
				uint64_t syncChecked = 0;
				uint64_t newlySynced = 0;
				uint64_t notSynced = 0;

				void log() const
				{
					std::cout << "sync checked: " << syncChecked << ", newly synced: " << newlySynced
							  << ", not synced: " << notSynced << std::endl;
				}
			};

			struct RunState
			{
				bool bInteractive = false;
				bool bQuit = false;
				SyncCountTrack syncCountTrack;
			};

			enum class EAction : uint8_t
			{
				Continue,
				Postpone,
				Quit,
				DoNothing,
				Open,
				Ignore,
				Create,
				Delete,
				FinishPath
			};

			enum class EStep : uint8_t
			{
				Continue,
				StopFile,
				StopRun
			};

			struct LatestCopy
			{
				std::filesystem::path path;
				uint64_t epochMs = 0;
				bool bFound = false;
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

		static void updateFileSet(const std::filesystem::path& folder,
			std::set<std::string>& fileSet,
			bool bOnlyGitIgnore,
			const GlobMatcherList& globMatcherList)
		{
			namespace fs = std::filesystem;
			if (!fs::is_directory(folder)) return;
			for (const auto& entry : fs::recursive_directory_iterator(folder))
			{
				if (!entry.is_regular_file()) continue;
				if (bOnlyGitIgnore && entry.path().filename() != ".gitignore") continue;
				if (isFileIgnored(entry.path(), globMatcherList)) continue;
				if (!bOnlyGitIgnore)
				{
					LOG_INFO("checking", entry.path().string());
					if (!utils::file::isTextFile(entry.path())) continue;
				}
				fileSet.insert(fs::relative(entry.path(), folder).generic_string());
			}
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

				const GlobMatcher matcher(gitIgnoreDir / "**" / pattern / "**");
				if (bNegate) globMatcherList.forceIncludeList.push_back(matcher);
				else globMatcherList.ignoreList.push_back(matcher);
			}
		}

		static void updateFolderFileMap(std::map<std::string, std::vector<FolderFile>>& folderFileMap,
			const std::string& relativePath,
			const std::string& folder)
		{
			namespace fs = std::filesystem;
			const fs::path path = fs::path(folder) / relativePath;
			std::optional<uint64_t> epochMs;
			if (fs::is_regular_file(path)) epochMs = utils::time::toEpochMs(fs::last_write_time(path));
			folderFileMap[relativePath].push_back(FolderFile{.folder = folder, .epochMs = epochMs});
		}

		static std::filesystem::path findContainingDir(const std::filesystem::path& path)
		{
			namespace fs = std::filesystem;
			fs::path current = path.parent_path();
			while (!current.empty())
			{
				if (fs::exists(current)) return current;
				const auto parent = current.parent_path();
				if (parent == current) break;
				current = parent;
			}
			return {};
		}

		static std::string getDiffCommand(const std::string& command,
			const std::string& editor,
			const std::filesystem::path& file,
			const std::filesystem::path& otherFile)
		{
			const std::string quotedFile = utils::str::quotePath(file.string());
			const std::string quotedOther = utils::str::quotePath(otherFile.string());
			std::string result;
			for (std::size_t index = 0; index < command.size();)
			{
				if (command.compare(index, 10, "$otherFile") == 0)
				{
					result += quotedOther;
					index += 10;
				}
				else if (command.compare(index, 7, "$editor") == 0)
				{
					result += editor;
					index += 7;
				}
				else if (command.compare(index, 5, "$file") == 0)
				{
					result += quotedFile;
					index += 5;
				}
				else if (command.compare(index, 2, "$2") == 0)
				{
					result += quotedOther;
					index += 2;
				}
				else if (command.compare(index, 2, "$1") == 0)
				{
					result += quotedFile;
					index += 2;
				}
				else result.push_back(command[index++]);
			}
			return result;
		}

		static void runCommand(const std::string& command)
		{
			std::system(command.c_str()); // NOLINT(cert-env33-c)
		}

		static char readKey(std::string_view prompt, std::string_view accepted)
		{
			std::cout << prompt << std::endl;
			Keyboard keyboard;
			for (;;)
			{
				const int key = keyboard.getKey();
				if (key < 0) continue;
				const auto lowered = static_cast<char>(std::tolower(static_cast<unsigned char>(key)));
				if (accepted.find(lowered) == std::string_view::npos) continue;
				std::cout << std::endl;
				return lowered;
			}
		}

		static void openFile(const std::string& editor, const std::filesystem::path& path)
		{
			runCommand(editor + " " + utils::str::quotePath(path.string()));
		}

		static void copyFileTo(const std::filesystem::path& source, const std::filesystem::path& dest)
		{
			namespace fs = std::filesystem;
			if (!fs::is_regular_file(source)) return;
			if (dest.has_parent_path()) fs::create_directories(dest.parent_path());
			fs::copy_file(source, dest, fs::copy_options::overwrite_existing);
		}

		static void touchRefusedCreate(const std::filesystem::path& destPath)
		{
			namespace fs = std::filesystem;
			if (destPath.has_parent_path()) fs::create_directories(destPath.parent_path());
			std::ofstream file(destPath, std::ios::binary);
			file.close();
			fs::remove(destPath);
		}

		static EAction actionFromDiffKey(char key)
		{
			switch (key)
			{
			case 'c': return EAction::Continue;
			case 'p': return EAction::Postpone;
			case 'q': return EAction::Quit;
			case 'i': return EAction::Ignore;
			default:  return EAction::Postpone;
			}
		}

		static EAction actionFromCreateDeleteKey(char key)
		{
			switch (key)
			{
			case 'c': return EAction::Create;
			case 'd': return EAction::Delete;
			case 'n': return EAction::DoNothing;
			case 'p': return EAction::Postpone;
			case 'i': return EAction::Ignore;
			case 'q': return EAction::Quit;
			default:  return EAction::DoNothing;
			}
		}

		static EAction handleDiff(RunState& runState,
			const std::string& editor,
			const std::string& diffCommand,
			const std::filesystem::path& file,
			const std::filesystem::path& latest)
		{
			const auto command = getDiffCommand(diffCommand, editor, latest, file);
			std::cout << command << std::endl;
			if (!runState.bInteractive) return EAction::Postpone;
			runCommand(command);
			for (;;)
			{
				const char key = readKey("c: continue, p: post-pone, o: open diff, i: ignore, q: quit", "cpoiq");
				if (key == 'o')
				{
					runCommand(command);
					continue;
				}
				return actionFromDiffKey(key);
			}
		}

		static EAction handleDeletion(RunState& runState,
			const std::string& editor,
			const std::filesystem::path& remainingPath,
			const std::filesystem::path& latestPath,
			const std::filesystem::path& dest)
		{
			namespace fs = std::filesystem;
			std::cout << "delete " << remainingPath.string() << std::endl;
			if (!runState.bInteractive) return EAction::Postpone;
			for (;;)
			{
				const char key
					= readKey("d: delete, c: create, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit", "dcnpioq");
				if (key == 'o')
				{
					openFile(editor, remainingPath);
					continue;
				}
				const auto action = actionFromCreateDeleteKey(key);
				if (action == EAction::Delete) fs::remove(remainingPath);
				else if (action == EAction::Create) copyFileTo(latestPath, dest);
				return action;
			}
		}

		static EAction handleCreation(
			RunState& runState, const std::string& editor, const std::filesystem::path& source, const std::filesystem::path& dest)
		{
			std::cout << "create " << source.string() << " -> " << dest.string() << std::endl;
			if (!runState.bInteractive) return EAction::Postpone;
			for (;;)
			{
				const char key
					= readKey("c: create, d: delete, n: do nothing, p: post-pone, o: open file, i: ignore, q: quit", "cdnpioq");
				if (key == 'o')
				{
					openFile(editor, source);
					continue;
				}
				const auto action = actionFromCreateDeleteKey(key);
				if (action == EAction::Create) copyFileTo(source, dest);
				else if (action == EAction::DoNothing) touchRefusedCreate(dest);
				return action;
			}
		}

		static void ignorePath(const Config& config, SavedConfig& savedConfig, const std::string& relativePath)
		{
			savedConfig.pathToIgnoreList.insert(relativePath);
			writeSavedConfig(config, savedConfig, false);
		}

		static bool bSyncTimeNewer(
			const SavedConfig& savedConfig, const std::string& relativePath, const std::vector<FolderFile>& folderFiles)
		{
			namespace fs = std::filesystem;
			const auto syncTime = savedConfig.findSyncTime(relativePath);
			if (!syncTime) return false;
			for (const auto& folderFile : folderFiles)
			{
				if (folderFile.epochMs)
				{
					if (!(*syncTime > *folderFile.epochMs)) return false;
					continue;
				}
				const auto dir = findContainingDir(fs::path(folderFile.folder) / relativePath);
				if (dir.empty() || !fs::exists(dir)) return false;
				if (!(*syncTime > utils::time::toEpochMs(fs::last_write_time(dir)))) return false;
			}
			return true;
		}

		static LatestCopy findLatest(const std::string& relativePath, const std::vector<FolderFile>& folderFiles)
		{
			namespace fs = std::filesystem;
			LatestCopy latest;
			for (const auto& folderFile : folderFiles)
			{
				if (!folderFile.epochMs) continue;
				if (latest.bFound && !(*folderFile.epochMs > latest.epochMs)) continue;
				latest.bFound = true;
				latest.epochMs = *folderFile.epochMs;
				latest.path = fs::path(folderFile.folder) / relativePath;
			}
			return latest;
		}

		static EStep consumeAction(EAction action,
			RunState& runState,
			const Config& config,
			SavedConfig& savedConfig,
			const std::string& relativePath,
			bool& bPostpone)
		{
			switch (action)
			{
			case EAction::Continue:
			case EAction::DoNothing:
			case EAction::Open:
			case EAction::Create:
			case EAction::Delete:
			case EAction::FinishPath: return EStep::Continue;
			case EAction::Postpone:	  bPostpone = true; return EStep::Continue;
			case EAction::Ignore:
				ignorePath(config, savedConfig, relativePath);
				++runState.syncCountTrack.syncChecked;
				++runState.syncCountTrack.newlySynced;
				return EStep::StopFile;
			case EAction::Quit: runState.bQuit = true; return EStep::StopRun;
			}
			return EStep::Continue;
		}

		static EAction processExisting(RunState& runState,
			const std::string& editor,
			const std::string& diffCommand,
			const std::string& relativePath,
			const FolderFile& folderFile,
			const LatestCopy& latest)
		{
			namespace fs = std::filesystem;
			if (!folderFile.epochMs || !latest.bFound || !(*folderFile.epochMs < latest.epochMs)) return EAction::Continue;
			const auto path = fs::path(folderFile.folder) / relativePath;
			if (!fs::is_regular_file(path) || utils::file::contentsEqual(path, latest.path)) return EAction::Continue;
			return handleDiff(runState, editor, diffCommand, path, latest.path);
		}

		static bool bExistingCopyRemoved(const std::string& relativePath, const std::vector<FolderFile>& folderFiles)
		{
			namespace fs = std::filesystem;
			for (const auto& copy : folderFiles)
			{
				if (!copy.epochMs) continue;
				if (!fs::is_regular_file(fs::path(copy.folder) / relativePath)) return true;
			}
			return false;
		}

		static EAction askDeletes(RunState& runState,
			const std::string& editor,
			const std::string& relativePath,
			const std::vector<FolderFile>& folderFiles,
			const LatestCopy& latest,
			const std::filesystem::path& dest,
			std::set<std::string>& askedFolders)
		{
			namespace fs = std::filesystem;
			bool bPostpone = false;
			for (const auto& copy : folderFiles)
			{
				if (!copy.epochMs || !askedFolders.insert(copy.folder).second) continue;
				const auto path = fs::path(copy.folder) / relativePath;
				if (!fs::is_regular_file(path)) continue;
				const auto action = handleDeletion(runState, editor, path, latest.path, dest);
				if (action == EAction::Quit || action == EAction::Ignore || action == EAction::Create) return action;
				if (action == EAction::Postpone) bPostpone = true;
			}
			return bPostpone ? EAction::Postpone : EAction::Continue;
		}

		static bool bDirectoryNewer(const std::filesystem::path& dest, uint64_t latestMs)
		{
			namespace fs = std::filesystem;
			const auto dir = findContainingDir(dest);
			if (dir.empty() || !fs::exists(dir)) return false;
			return utils::time::toEpochMs(fs::last_write_time(dir)) > latestMs;
		}

		static EAction processMissing(RunState& runState,
			const std::string& editor,
			const std::string& relativePath,
			const FolderFile& folderFile,
			const std::vector<FolderFile>& folderFiles,
			const LatestCopy& latest,
			std::set<std::string>& askedFolders,
			std::vector<std::filesystem::path>& refusedDests)
		{
			namespace fs = std::filesystem;
			if (!latest.bFound) return EAction::Continue;
			const auto dest = fs::path(folderFile.folder) / relativePath;
			if (bDirectoryNewer(dest, latest.epochMs))
			{
				const auto action = askDeletes(runState, editor, relativePath, folderFiles, latest, dest, askedFolders);
				if (action == EAction::Create) return EAction::Continue;
				return action;
			}
			const auto action = handleCreation(runState, editor, latest.path, dest);
			if (action == EAction::DoNothing) refusedDests.push_back(dest);
			if (action != EAction::Delete) return action;
			const auto deleteAction = askDeletes(runState, editor, relativePath, folderFiles, latest, dest, askedFolders);
			if (deleteAction == EAction::Quit || deleteAction == EAction::Ignore || deleteAction == EAction::Postpone
				|| deleteAction == EAction::Create)
				return deleteAction == EAction::Create ? EAction::Continue : deleteAction;
			return bExistingCopyRemoved(relativePath, folderFiles) ? EAction::FinishPath : EAction::Continue;
		}

		static uint64_t syncTimeAfterTouch(const std::vector<std::filesystem::path>& refusedDests)
		{
			namespace fs = std::filesystem;
			auto timeMs = utils::time::nowEpochMs();
			for (const auto& dest : refusedDests)
			{
				const auto dir = dest.parent_path();
				if (dir.empty() || !fs::exists(dir)) continue;
				const auto dirMs = utils::time::toEpochMs(fs::last_write_time(dir));
				if (timeMs <= dirMs) timeMs = dirMs + 1;
			}
			return timeMs;
		}

		static void markSynced(const Config& config,
			SavedConfig& savedConfig,
			const std::string& relativePath,
			const std::vector<std::filesystem::path>& refusedDests)
		{
			savedConfig.setSyncTime(relativePath, syncTimeAfterTouch(refusedDests));
			writeSavedConfig(config, savedConfig, false);
		}

		static void runFile(RunState& runState,
			const Config& config,
			SavedConfig& savedConfig,
			const std::string& editor,
			const std::string& diffCommand,
			const std::string& relativePath,
			const std::vector<FolderFile>& folderFiles)
		{
			if (bSyncTimeNewer(savedConfig, relativePath, folderFiles))
			{
				++runState.syncCountTrack.syncChecked;
				return;
			}

			const auto latest = findLatest(relativePath, folderFiles);
			bool bPostpone = false;
			bool bFinishPath = false;
			std::set<std::string> askedFolders;
			std::vector<std::filesystem::path> refusedDests;
			for (const auto& folderFile : folderFiles)
			{
				const auto action
					= folderFile.epochMs
						? processExisting(runState, editor, diffCommand, relativePath, folderFile, latest)
						: processMissing(
							  runState, editor, relativePath, folderFile, folderFiles, latest, askedFolders, refusedDests);
				if (action == EAction::FinishPath) bFinishPath = true;
				const auto step = consumeAction(action, runState, config, savedConfig, relativePath, bPostpone);
				if (step != EStep::Continue) return;
				if (bFinishPath) break;
			}

			if (!runState.bInteractive || bPostpone)
			{
				++runState.syncCountTrack.syncChecked;
				++runState.syncCountTrack.notSynced;
				return;
			}

			markSynced(config, savedConfig, relativePath, refusedDests);
			++runState.syncCountTrack.syncChecked;
			++runState.syncCountTrack.newlySynced;
		}

		static GlobMatcherList makeMatcherList(const SavedConfig& savedConfig)
		{
			GlobMatcherList matchers;
			for (const auto& folder : savedConfig.folderToSyncList)
			{
				matchers.ignoreList.emplace_back(std::filesystem::path(folder) / ".git");
				for (const auto& pathToIgnore : savedConfig.pathToIgnoreList)
					matchers.ignoreList.emplace_back(std::filesystem::path(folder) / pathToIgnore);
			}
			for (const auto& folder : savedConfig.folderToSyncList)
			{
				LOG_INFO("loading .gitignore", folder);
				std::set<std::string> gitIgnoreFileSet;
				updateFileSet(folder, gitIgnoreFileSet, true, matchers);
				for (const auto& relativePath : gitIgnoreFileSet)
					updateMatchersFromGitIgnore(std::filesystem::path(folder) / relativePath, matchers);
			}
			return matchers;
		}

		static std::map<std::string, std::vector<FolderFile>> makeFolderFileMap(
			const SavedConfig& savedConfig, const GlobMatcherList& matchers)
		{
			std::set<std::string> allFoldersFileSet;
			for (const auto& folder : savedConfig.folderToSyncList)
			{
				const auto before = allFoldersFileSet.size();
				LOG_INFO("scanning", folder);
				updateFileSet(folder, allFoldersFileSet, false, matchers);
				LOG_INFO("scanned", folder, "added", allFoldersFileSet.size() - before);
			}

			std::map<std::string, std::vector<FolderFile>> folderFileMap;
			for (const auto& relativePath : allFoldersFileSet)
				for (const auto& folder : savedConfig.folderToSyncList) updateFolderFileMap(folderFileMap, relativePath, folder);
			LOG_INFO("collected", folderFileMap.size(), "paths");
			return folderFileMap;
		}
	} // namespace detail

	void run(const Config& config, SavedConfig& savedConfig)
	{
		detail::RunState runState;
		runState.bInteractive = !config.sync.run.bNonInteractive;
		const std::string editor = savedConfig.editorCommand.empty() ? DEFAULT_EDITOR_COMMAND : savedConfig.editorCommand;
		const std::string diffCommand = savedConfig.diffCommand.empty() ? DEFAULT_DIFF_COMMAND : savedConfig.diffCommand;

		LOG_INFO("sync run",
			savedConfig.folderToSyncList.size(),
			"folders",
			(runState.bInteractive ? "interactive" : "non-interactive"));

		const auto matchers = detail::makeMatcherList(savedConfig);
		const auto folderFileMap = detail::makeFolderFileMap(savedConfig, matchers);
		std::size_t index = 0;
		const auto total = folderFileMap.size();
		for (const auto& [relativePath, folderFiles] : folderFileMap)
		{
			++index;
			LOG_INFO("comparing", index, "/", total, relativePath);
			detail::runFile(runState, config, savedConfig, editor, diffCommand, relativePath, folderFiles);
			if (runState.bQuit) break;
		}
		runState.syncCountTrack.log();
	}

	void status(const Config& config, const SavedConfig& savedConfig)
	{
		// TODO: implement main_sync::status
		(void)config;
		(void)savedConfig;
	}

	void confirm(const Config& config, SavedConfig& savedConfig)
	{
		// TODO: implement main_sync::confirm
		(void)config;
		(void)savedConfig;
	}
} // namespace main_sync
