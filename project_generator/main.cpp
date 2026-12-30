#include "SavedConfig.hpp"
#include "jwrap/jwrap.hpp"
#include "logger/logger.h"
#include <chrono>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <lyra/lyra.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
	struct Entry
	{
		std::string path;
		std::optional<std::string> content; // missing or null: folder; any string, including "": file
	};

	struct ProjectSpec
	{
		std::optional<std::string> $schema; // JSON key "$schema"; ignored while creating files
		std::vector<Entry> entries;			// created in this order
		std::optional<SavedConfig> savedConfig;
	};
} // namespace

JW_JSON_OBJECT(Entry, path, content);

JW_JSON_OBJECT(ProjectSpec, $schema, entries, savedConfig);

namespace
{
	struct Arguments
	{
		bool bShowHelp = false;
		bool bSchema = false;
		std::string specPath;
		std::string outDir = "out";
	};

	std::optional<Arguments> parseArguments(int argc, char* argv[], int& outExitCode)
	{
		Arguments arguments;
		auto cli = lyra::cli() | lyra::help(arguments.bShowHelp)
				 | lyra::opt(arguments.bSchema)["--schema"]("print the JSON schema and exit")
				 | lyra::opt(arguments.outDir, "dir")["--out"]("output directory (default: out); deleted and recreated")
				 | lyra::arg(arguments.specPath, "spec.json")("JSON spec of files and folders").optional();

		const auto result = cli.parse({argc, argv});
		if (arguments.bShowHelp)
		{
			std::cout << cli;
			outExitCode = EXIT_SUCCESS;
			return std::nullopt;
		}
		if (!result)
		{
			std::cerr << "Error in command line: " << result.message() << std::endl;
			outExitCode = EXIT_FAILURE;
			return std::nullopt;
		}
		return arguments;
	}

	ProjectSpec readSpec(const std::filesystem::path& specPath)
	{
		std::ifstream file(specPath, std::ios::binary);
		if (!file) throw std::runtime_error("Failed to read spec file: " + specPath.string());

		const std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
		return jw::from_json<ProjectSpec>(jw::parse(content));
	}

	std::filesystem::path prepareOutDir(const std::filesystem::path& outDir)
	{
		namespace fs = std::filesystem;

		const fs::path absolute = fs::absolute(outDir).lexically_normal();
		if (absolute == fs::current_path().lexically_normal() || absolute == absolute.root_path())
			throw std::runtime_error("output directory cannot be the current directory or a filesystem root");

		if (fs::exists(absolute))
		{
			LOG_INFO("removing", absolute.string());
			fs::remove_all(absolute);
		}
		LOG_INFO("creating", absolute.string());
		fs::create_directories(absolute);
		return absolute;
	}

	void createEntry(const std::filesystem::path& outRoot, const Entry& entry)
	{
		namespace fs = std::filesystem;

		const fs::path raw(entry.path);
		if (raw.empty()) throw std::runtime_error("path is empty");
		if (raw.is_absolute() || raw.has_root_name() || raw.has_root_directory())
			throw std::runtime_error("path is absolute: " + entry.path);

		const fs::path destination = (outRoot / raw).lexically_normal();
		const fs::path relative = destination.lexically_relative(outRoot);
		if (relative.empty() || *relative.begin() == "..")
			throw std::runtime_error("path escapes the output directory: " + entry.path);

		if (!entry.content.has_value())
		{
			fs::create_directories(destination);
			return;
		}

		const fs::path parent = destination.parent_path();
		if (!parent.empty()) fs::create_directories(parent);

		std::ofstream ofs(destination, std::ios::binary | std::ios::trunc);
		if (!ofs) throw std::runtime_error("failed to create file: " + destination.string());
		ofs << *entry.content;
		if (!ofs) throw std::runtime_error("failed to write file: " + destination.string());
	}

	void writeSavedConfig(const std::filesystem::path& outRoot, const SavedConfig& savedConfig)
	{
		const std::filesystem::path configPath = outRoot / ".folder_sync_config.json";
		LOG_INFO("writing", configPath.string());
		std::ofstream ofs(configPath);
		if (!ofs) throw std::runtime_error("failed to create " + configPath.string());
		ofs << jw::stringify(jw::to_value(savedConfig), true);
		if (!ofs) throw std::runtime_error("failed to write " + configPath.string());
	}
} // namespace

int main(int argc, char* argv[])
{
	INIT_LOG_PATH_OFFSET();

	int exitCode = EXIT_SUCCESS;
	const auto optArguments = parseArguments(argc, argv, exitCode);
	if (!optArguments) return exitCode;
	const auto& arguments = *optArguments;

	try
	{
		if (arguments.bSchema)
		{
			std::cout << jw::stringify(jw::schema::of<ProjectSpec>(), true) << '\n';
			return EXIT_SUCCESS;
		}
		if (arguments.specPath.empty())
		{
			std::cerr << "Error: missing spec.json" << std::endl;
			return EXIT_FAILURE;
		}

		const ProjectSpec spec = readSpec(arguments.specPath);
		LOG_INFO("reading spec", arguments.specPath, spec.entries.size(), "entries");
		const std::filesystem::path outRoot = prepareOutDir(arguments.outDir);
		// File times come back in whole seconds, so each entry waits until the next write
		// falls in a later second. That keeps a later copy, and a directory written later, newer.
		std::size_t index = 0;
		const auto total = spec.entries.size();
		for (const Entry& entry : spec.entries)
		{
			++index;
			const char* kind = entry.content.has_value() ? "file" : "folder";
			LOG_INFO("creating", index, "/", total, kind, entry.path);
			createEntry(outRoot, entry);
			std::this_thread::sleep_for(std::chrono::milliseconds(1200));
		}
		if (spec.savedConfig.has_value()) writeSavedConfig(outRoot, *spec.savedConfig);
		LOG_INFO("generated", outRoot.string());
	}
	catch (const std::exception& exception)
	{
		std::cerr << exception.what() << std::endl;
		return EXIT_FAILURE;
	}

	return EXIT_SUCCESS;
}
