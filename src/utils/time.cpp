#include "time.hpp"
#include <chrono>
#include <cstdint>
#include <filesystem>

namespace utils::time
{
	uint64_t toEpochMs(std::filesystem::file_time_type time)
	{
		const auto systemTime = std::chrono::clock_cast<std::chrono::system_clock>(time);
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(systemTime.time_since_epoch()).count();
		if (ms <= 0) return 0;
		return static_cast<uint64_t>(ms);
	}

	uint64_t nowEpochMs()
	{
		const auto ms
			= std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		if (ms <= 0) return 0;
		return static_cast<uint64_t>(ms);
	}
} // namespace utils::time
