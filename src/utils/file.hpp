#pragma once

#include <filesystem>
#include <string>

namespace utils::file
{
	// read entire file into content; return false on failure
	bool tryReadFile(const std::filesystem::path& path, std::string& content);

} // namespace utils::file
