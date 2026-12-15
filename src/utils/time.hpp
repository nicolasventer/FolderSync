#pragma once

#include <cstdint>
#include <filesystem>

namespace utils::time
{
	// file or directory mtime as Unix epoch milliseconds
	uint64_t toEpochMs(std::filesystem::file_time_type time);

	// current time as Unix epoch milliseconds
	uint64_t nowEpochMs();
} // namespace utils::time
