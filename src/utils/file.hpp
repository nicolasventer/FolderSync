#pragma once

#include <filesystem>
#include <string>

namespace utils::file
{
	// read entire file into content; return false on failure
	bool tryReadFile(const std::filesystem::path& path, std::string& content);

	// false when the file contains a NUL byte or cannot be read; an empty file is text
	bool isTextFile(const std::filesystem::path& path);

	// true when both files can be read and their bytes are equal
	bool contentsEqual(const std::filesystem::path& left, const std::filesystem::path& right);
} // namespace utils::file
