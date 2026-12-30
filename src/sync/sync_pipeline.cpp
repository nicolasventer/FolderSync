#include "sync_pipeline.hpp"
#include "Config.hpp"
#include "GlobMatcher.hpp"
#include "SavedConfig.hpp"
#include "keyboard/Keyboard.hpp"
#include "logger/logger.h"
#include "main_pipeline.hpp"
#include "rang/rang.hpp"
#include "utils/diff/diff.hpp"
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

			struct ProjectFile
			{
				std::string project;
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

			struct ReferenceFile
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

		static void updateFileSet(const std::filesystem::path& project,
			std::set<std::string>& fileSet,
			bool bOnlyGitIgnore,
			const GlobMatcherList& globMatcherList)
		{
			namespace fs = std::filesystem;
			if (!fs::is_directory(project)) return;
			for (const auto& entry : fs::recursive_directory_iterator(project))
			{
				if (!entry.is_regular_file()) continue;
				if (bOnlyGitIgnore && entry.path().filename() != ".gitignore") continue;
				if (isFileIgnored(entry.path(), globMatcherList)) continue;
				if (!bOnlyGitIgnore)
				{
					LOG_INFO("checking", entry.path().string());
					if (!utils::file::isTextFile(entry.path())) continue;
				}
				fileSet.insert(fs::relative(entry.path(), project).generic_string());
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

		static void updateProjectFileMap(std::map<std::string, std::vector<ProjectFile>>& projectFileMap,
			const std::string& relativePath,
			const std::string& project)
		{
			namespace fs = std::filesystem;
			const fs::path path = fs::path(project) / relativePath;
			std::optional<uint64_t> epochMs;
			if (fs::is_regular_file(path)) epochMs = utils::time::toEpochMs(fs::last_write_time(path));
			projectFileMap[relativePath].push_back(ProjectFile{.project = project, .epochMs = epochMs});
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
			namespace fs = std::filesystem;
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
				else if (action == EAction::Delete) fs::remove(source);
				return action;
			}
		}

		static void ignorePath(const Config& config, SavedConfig& savedConfig, const std::string& relativePath)
		{
			savedConfig.pathToIgnoreList.insert(relativePath);
			writeSavedConfig(config, savedConfig, false);
		}

		static ReferenceFile getReferenceFile(
			const std::string& relativePath, const std::vector<ProjectFile>& projectFiles, const SavedConfig& savedConfig)
		{
			namespace fs = std::filesystem;

			ReferenceFile referenceFile;

			const auto* syncData = savedConfig.findSyncData(relativePath);
			const auto* syncedProjects = syncData == nullptr ? nullptr : &syncData->projectList;

			const auto consider = [&](bool bSyncedOnly)
			{
				for (const auto& projectFile : projectFiles)
				{
					if (!projectFile.epochMs) continue;
					if (bSyncedOnly && (syncedProjects == nullptr || !syncedProjects->contains(projectFile.project))) continue;
					if (referenceFile.bFound && !(*projectFile.epochMs > referenceFile.epochMs)) continue;
					referenceFile.bFound = true;
					referenceFile.epochMs = *projectFile.epochMs;
					referenceFile.path = fs::path(projectFile.project) / relativePath;
				}
			};

			// projectFiles lists every project, but a project may not have the file.
			// Prefer copies already in projectList; if none of those remain, fall back to the other projects.
			if (syncedProjects != nullptr && !syncedProjects->empty()) consider(true);
			if (!referenceFile.bFound) consider(false);

			return referenceFile;
		}

		static std::optional<uint64_t> getLatestEpoch(const std::vector<ProjectFile>& projectFiles)
		{
			std::optional<uint64_t> latestEpoch;
			for (const auto& projectFile : projectFiles)
			{
				if (!projectFile.epochMs) continue;
				if (latestEpoch && !(*projectFile.epochMs > *latestEpoch)) continue;
				latestEpoch = projectFile.epochMs;
			}
			return latestEpoch;
		}

		enum class ECopyStatus : uint8_t
		{
			None,
			Modified,
			Created,
			Deleted
		};

		static bool bSkipSyncedCopy(
			const SyncData* syncData, const std::optional<uint64_t>& latestEpoch, const ProjectFile& projectFile)
		{
			if (!projectFile.epochMs) return false;
			if (syncData == nullptr || !latestEpoch || !(syncData->lastSyncTime > *latestEpoch)) return false;
			return syncData->projectList.contains(projectFile.project);
		}

		static ECopyStatus classifyExistingCopy(
			const std::string& relativePath, const ProjectFile& projectFile, const ReferenceFile& referenceFile)
		{
			namespace fs = std::filesystem;
			if (!projectFile.epochMs || !referenceFile.bFound) return ECopyStatus::None;
			const auto path = fs::path(projectFile.project) / relativePath;
			if (path == referenceFile.path) return ECopyStatus::None;
			if (!fs::is_regular_file(path) || utils::file::contentsEqual(path, referenceFile.path)) return ECopyStatus::None;
			return ECopyStatus::Modified;
		}

		static ECopyStatus classifyMissingCopy(const SavedConfig& savedConfig,
			const std::string& relativePath,
			const std::string& project,
			const ReferenceFile& referenceFile)
		{
			if (!referenceFile.bFound) return ECopyStatus::None;
			const auto syncTime = savedConfig.findSyncTime(relativePath, project);
			if (syncTime && *syncTime > referenceFile.epochMs) return ECopyStatus::Deleted;
			if (syncTime && *syncTime == referenceFile.epochMs) return ECopyStatus::None;
			return ECopyStatus::Created;
		}

		static ECopyStatus classifyCopy(const SavedConfig& savedConfig,
			const std::string& relativePath,
			const ProjectFile& projectFile,
			const ReferenceFile& referenceFile)
		{
			if (projectFile.epochMs) return classifyExistingCopy(relativePath, projectFile, referenceFile);
			return classifyMissingCopy(savedConfig, relativePath, projectFile.project, referenceFile);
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
			const ProjectFile& projectFile,
			const ReferenceFile& referenceFile)
		{
			namespace fs = std::filesystem;
			if (classifyExistingCopy(relativePath, projectFile, referenceFile) != ECopyStatus::Modified) return EAction::Continue;
			const auto path = fs::path(projectFile.project) / relativePath;
			return handleDiff(runState, editor, diffCommand, path, referenceFile.path);
		}

		static bool bExistingCopyRemoved(const std::string& relativePath, const std::vector<ProjectFile>& projectFiles)
		{
			namespace fs = std::filesystem;
			for (const auto& copy : projectFiles)
			{
				if (!copy.epochMs) continue;
				if (!fs::is_regular_file(fs::path(copy.project) / relativePath)) return true;
			}
			return false;
		}

		static EAction askDeletes(RunState& runState,
			const std::string& editor,
			const std::string& relativePath,
			const std::vector<ProjectFile>& projectFiles,
			const ReferenceFile& referenceFile,
			const std::filesystem::path& dest,
			std::set<std::string>& askedProjects)
		{
			namespace fs = std::filesystem;
			bool bPostpone = false;
			for (const auto& copy : projectFiles)
			{
				if (!copy.epochMs || !askedProjects.insert(copy.project).second) continue;
				const auto path = fs::path(copy.project) / relativePath;
				if (!fs::is_regular_file(path)) continue;
				const auto action = handleDeletion(runState, editor, path, referenceFile.path, dest);
				if (action == EAction::Quit || action == EAction::Ignore || action == EAction::Create) return action;
				if (action == EAction::Postpone) bPostpone = true;
			}
			return bPostpone ? EAction::Postpone : EAction::Continue;
		}

		static EAction processMissing(RunState& runState,
			const SavedConfig& savedConfig,
			const std::string& editor,
			const std::string& relativePath,
			const ProjectFile& projectFile,
			const std::vector<ProjectFile>& projectFiles,
			const ReferenceFile& referenceFile,
			std::set<std::string>& askedProjects)
		{
			namespace fs = std::filesystem;
			const auto copyStatus = classifyMissingCopy(savedConfig, relativePath, projectFile.project, referenceFile);
			if (copyStatus == ECopyStatus::None) return EAction::Continue;
			const auto dest = fs::path(projectFile.project) / relativePath;
			if (copyStatus == ECopyStatus::Deleted)
			{
				const auto action = askDeletes(runState, editor, relativePath, projectFiles, referenceFile, dest, askedProjects);
				if (action == EAction::Create) return EAction::Continue;
				return action;
			}
			const auto action = handleCreation(runState, editor, referenceFile.path, dest);
			if (action != EAction::Delete) return action;
			const auto deleteAction
				= askDeletes(runState, editor, relativePath, projectFiles, referenceFile, dest, askedProjects);
			if (deleteAction == EAction::Quit || deleteAction == EAction::Ignore || deleteAction == EAction::Postpone
				|| deleteAction == EAction::Create)
				return deleteAction == EAction::Create ? EAction::Continue : deleteAction;
			return bExistingCopyRemoved(relativePath, projectFiles) ? EAction::FinishPath : EAction::Continue;
		}

		static void runFile(RunState& runState,
			const Config& config,
			SavedConfig& savedConfig,
			const std::string& editor,
			const std::string& diffCommand,
			const std::string& relativePath,
			const std::vector<ProjectFile>& projectFiles)
		{
			const auto referenceFile = getReferenceFile(relativePath, projectFiles, savedConfig);
			const auto latestEpoch = getLatestEpoch(projectFiles);
			const auto* syncData = savedConfig.findSyncData(relativePath);
			bool bAnyPostpone = false;
			bool bAnyUnsynced = false;
			bool bFinishPath = false;
			std::set<std::string> askedProjects;
			std::set<std::string> syncedProjects;
			for (const auto& projectFile : projectFiles)
			{
				if (bSkipSyncedCopy(syncData, latestEpoch, projectFile))
				{
					syncedProjects.insert(projectFile.project);
					continue;
				}
				bAnyUnsynced = true;
				bool bPostpone = false;
				const auto action = projectFile.epochMs
									  ? processExisting(runState, editor, diffCommand, relativePath, projectFile, referenceFile)
									  : processMissing(runState,
											savedConfig,
											editor,
											relativePath,
											projectFile,
											projectFiles,
											referenceFile,
											askedProjects);
				if (action == EAction::FinishPath) bFinishPath = true;
				const auto step = consumeAction(action, runState, config, savedConfig, relativePath, bPostpone);
				if (step != EStep::Continue) return;
				if (bPostpone) bAnyPostpone = true;
				else syncedProjects.insert(projectFile.project);
				if (bFinishPath) break;
			}

			if (runState.bInteractive)
			{
				savedConfig.setSyncTime(relativePath, syncedProjects);
				writeSavedConfig(config, savedConfig, false);
			}

			++runState.syncCountTrack.syncChecked;
			if (!bAnyUnsynced) return;
			if (!runState.bInteractive || bAnyPostpone)
			{
				++runState.syncCountTrack.notSynced;
				return;
			}
			++runState.syncCountTrack.newlySynced;
		}

		static GlobMatcherList makeMatcherList(const SavedConfig& savedConfig)
		{
			GlobMatcherList matchers;
			for (const auto& project : savedConfig.projectToSyncList)
			{
				matchers.ignoreList.emplace_back(std::filesystem::path(project) / ".git");
				for (const auto& pathToIgnore : savedConfig.pathToIgnoreList)
					matchers.ignoreList.emplace_back(std::filesystem::path(project) / pathToIgnore);
			}
			for (const auto& project : savedConfig.projectToSyncList)
			{
				LOG_INFO("loading .gitignore", project);
				std::set<std::string> gitIgnoreFileSet;
				updateFileSet(project, gitIgnoreFileSet, true, matchers);
				for (const auto& relativePath : gitIgnoreFileSet)
					updateMatchersFromGitIgnore(std::filesystem::path(project) / relativePath, matchers);
			}
			return matchers;
		}

		static std::map<std::string, std::vector<ProjectFile>> makeProjectFileMap(
			const SavedConfig& savedConfig, const GlobMatcherList& matchers)
		{
			std::set<std::string> allProjectsFileSet;
			for (const auto& project : savedConfig.projectToSyncList)
			{
				const auto before = allProjectsFileSet.size();
				LOG_INFO("scanning", project);
				updateFileSet(project, allProjectsFileSet, false, matchers);
				LOG_INFO("scanned", project, "added", allProjectsFileSet.size() - before);
			}

			std::map<std::string, std::vector<ProjectFile>> projectFileMap;
			for (const auto& relativePath : allProjectsFileSet)
				for (const auto& project : savedConfig.projectToSyncList)
					updateProjectFileMap(projectFileMap, relativePath, project);
			LOG_INFO("collected", projectFileMap.size(), "paths");
			return projectFileMap;
		}

		static std::string normalizeProjectPath(
			const Config& config, const std::string& pathStr, const std::filesystem::path& initialCwd)
		{
			namespace fs = std::filesystem;
			const auto path = fs::path(pathStr);
			const auto pathFromInitialCwd = path.is_absolute() ? path : initialCwd / path;
			return config.bGlobal ? fs::absolute(pathFromInitialCwd).lexically_normal().string()
								  : fs::relative(pathFromInitialCwd, fs::current_path()).string();
		}

		static bool bPresentInEveryProject(const std::vector<ProjectFile>& projectFiles)
		{
			for (const auto& projectFile : projectFiles)
				if (!projectFile.epochMs) return false;
			return !projectFiles.empty();
		}

		static bool bSameContentInEveryProject(const std::string& relativePath, const std::vector<ProjectFile>& projectFiles)
		{
			namespace fs = std::filesystem;
			std::optional<fs::path> firstPath;
			for (const auto& projectFile : projectFiles)
			{
				const auto path = fs::path(projectFile.project) / relativePath;
				if (!firstPath)
				{
					firstPath = path;
					continue;
				}
				if (!utils::file::contentsEqual(*firstPath, path)) return false;
			}
			return firstPath.has_value();
		}

		static bool writeTextFile(const std::filesystem::path& dest, const std::string& content)
		{
			namespace fs = std::filesystem;
			if (dest.has_parent_path()) fs::create_directories(dest.parent_path());
			std::ofstream file(dest, std::ios::binary);
			if (!file) return false;
			file.write(content.data(), static_cast<std::streamsize>(content.size()));
			return static_cast<bool>(file);
		}

		static bool readProjectContents(
			const std::string& relativePath, const std::vector<ProjectFile>& projectFiles, std::vector<std::string>& contents)
		{
			namespace fs = std::filesystem;
			contents.clear();
			contents.reserve(projectFiles.size());
			for (const auto& projectFile : projectFiles)
			{
				std::string content;
				if (!utils::file::tryReadFile(fs::path(projectFile.project) / relativePath, content)) return false;
				contents.push_back(std::move(content));
			}
			return true;
		}

		static std::string copyPathString(const std::string& project, const std::string& relativePath)
		{
			return (std::filesystem::path(project) / relativePath).generic_string();
		}

		static void printStatusLine(ECopyStatus copyStatus, const std::string& path)
		{
			static constexpr auto orange = "\033[38;2;255;165;0m";

			switch (copyStatus)
			{
			case ECopyStatus::Modified: std::cout << orange << 'M'; break;
			case ECopyStatus::Created:	std::cout << rang::fgB::green << 'C'; break;
			case ECopyStatus::Deleted:	std::cout << rang::fgB::red << 'D'; break;
			case ECopyStatus::None:		return;
			}
			std::cout << ' ' << path << rang::fg::reset << std::endl;
		}
	} // namespace detail

	void run(const Config& config, SavedConfig& savedConfig)
	{
		detail::RunState runState;
		runState.bInteractive = !config.sync.run.bNonInteractive;
		const std::string editor = savedConfig.editorCommand.empty() ? DEFAULT_EDITOR_COMMAND : savedConfig.editorCommand;
		const std::string diffCommand = savedConfig.diffCommand.empty() ? DEFAULT_DIFF_COMMAND : savedConfig.diffCommand;

		LOG_INFO("sync run",
			savedConfig.projectToSyncList.size(),
			"projects",
			(runState.bInteractive ? "interactive" : "non-interactive"));

		const auto matchers = detail::makeMatcherList(savedConfig);
		const auto projectFileMap = detail::makeProjectFileMap(savedConfig, matchers);
		std::size_t index = 0;
		const auto total = projectFileMap.size();
		for (const auto& [relativePath, projectFiles] : projectFileMap)
		{
			++index;
			LOG_INFO("comparing", index, "/", total, relativePath);
			detail::runFile(runState, config, savedConfig, editor, diffCommand, relativePath, projectFiles);
			if (runState.bQuit) break;
		}
		runState.syncCountTrack.log();
	}

	void status(const Config& config, const SavedConfig& savedConfig)
	{
		(void)config;

		LOG_INFO("sync status", savedConfig.projectToSyncList.size(), "projects");

		const auto matchers = detail::makeMatcherList(savedConfig);
		const auto projectFileMap = detail::makeProjectFileMap(savedConfig, matchers);

		uint64_t modified = 0;
		uint64_t created = 0;
		uint64_t deleted = 0;
		uint64_t alreadySynced = 0;

		for (const auto& [relativePath, projectFiles] : projectFileMap)
		{
			const auto referenceFile = detail::getReferenceFile(relativePath, projectFiles, savedConfig);
			const auto latestEpoch = detail::getLatestEpoch(projectFiles);
			const auto* syncData = savedConfig.findSyncData(relativePath);
			bool bAllSkipped = !projectFiles.empty();
			bool bAskDeletes = false;

			for (const auto& projectFile : projectFiles)
			{
				if (detail::bSkipSyncedCopy(syncData, latestEpoch, projectFile)) continue;
				bAllSkipped = false;

				const auto copyStatus = detail::classifyCopy(savedConfig, relativePath, projectFile, referenceFile);
				if (copyStatus == detail::ECopyStatus::None) continue;
				if (copyStatus == detail::ECopyStatus::Deleted)
				{
					bAskDeletes = true;
					continue;
				}

				detail::printStatusLine(copyStatus, detail::copyPathString(projectFile.project, relativePath));
				if (copyStatus == detail::ECopyStatus::Modified) ++modified;
				else if (copyStatus == detail::ECopyStatus::Created) ++created;
			}

			if (bAskDeletes)
			{
				namespace fs = std::filesystem;
				for (const auto& copy : projectFiles)
				{
					if (!copy.epochMs) continue;
					const auto path = fs::path(copy.project) / relativePath;
					if (!fs::is_regular_file(path)) continue;
					detail::printStatusLine(detail::ECopyStatus::Deleted, detail::copyPathString(copy.project, relativePath));
					++deleted;
				}
			}

			if (bAllSkipped) ++alreadySynced;
		}

		if (modified == 0 && created == 0 && deleted == 0) std::cout << "nothing to sync" << std::endl;
		std::cout << "modified: " << modified << ", created: " << created << ", deleted: " << deleted
				  << ", already synced: " << alreadySynced << std::endl;
	}

	bool create(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd)
	{
		namespace fs = std::filesystem;

		if (savedConfig.projectToSyncList.empty())
		{
			std::cerr << "Error: no synced projects to create from" << std::endl;
			return false;
		}
		if (config.sync.create.projectPath.empty())
		{
			std::cerr << "Error: sync create requires a path" << std::endl;
			return false;
		}

		const auto destProject = detail::normalizeProjectPath(config, config.sync.create.projectPath, initialCwd);
		if (savedConfig.projectToSyncList.contains(destProject))
		{
			std::cerr << "Error: project already in the sync list: " << destProject << std::endl;
			return false;
		}

		const fs::path destRoot = destProject;
		if (fs::exists(destRoot) && !fs::is_directory(destRoot))
		{
			std::cerr << "Error: create path is not a directory: " << destRoot.string() << std::endl;
			return false;
		}
		fs::create_directories(destRoot);

		LOG_INFO("sync create", destProject, "from", savedConfig.projectToSyncList.size(), "projects");

		const auto matchers = detail::makeMatcherList(savedConfig);
		const auto projectFileMap = detail::makeProjectFileMap(savedConfig, matchers);

		uint64_t copied = 0;
		uint64_t combined = 0;
		uint64_t skipped = 0;
		for (const auto& [relativePath, projectFiles] : projectFileMap)
		{
			if (!detail::bPresentInEveryProject(projectFiles))
			{
				++skipped;
				continue;
			}

			const auto destPath = destRoot / relativePath;
			if (detail::bSameContentInEveryProject(relativePath, projectFiles))
			{
				detail::copyFileTo(fs::path(projectFiles.front().project) / relativePath, destPath);
				++copied;
			}
			else
			{
				std::vector<std::string> contents;
				if (!detail::readProjectContents(relativePath, projectFiles, contents))
				{
					std::cerr << "Failed to read copies of " << relativePath << std::endl;
					return false;
				}
				if (!detail::writeTextFile(destPath, utils::diff::combineCommon(contents)))
				{
					std::cerr << "Failed to write " << destPath.string() << std::endl;
					return false;
				}
				++combined;
			}

			const auto referenceFile = detail::getReferenceFile(relativePath, projectFiles, savedConfig);
			if (!referenceFile.bFound || !fs::is_regular_file(destPath))
			{
				std::cerr << "Failed to create " << destPath.string() << std::endl;
				return false;
			}
			fs::last_write_time(destPath, fs::last_write_time(referenceFile.path));
		}

		savedConfig.projectToSyncList.insert(destProject);
		writeSavedConfig(config, savedConfig, true);
		std::cout << "created " << destProject << ": copied " << copied << ", combined " << combined << ", skipped " << skipped
				  << std::endl;
		return true;
	}

	void reset(const Config& config, SavedConfig& savedConfig)
	{
		savedConfig.lastSyncTimeMap.clear();
		writeSavedConfig(config, savedConfig, true);
	}
} // namespace main_sync
