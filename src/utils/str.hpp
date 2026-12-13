#pragma once

#include <string_view>
#include <vector>

namespace utils::str
{
	// true when str starts with prefix; optionally return the remainder
	bool bStartWith(std::string_view str, std::string_view prefix, std::string_view* strWithoutPrefix = nullptr);

	// true when str ends with suffix; optionally return the prefix
	bool bEndWith(std::string_view str, std::string_view suffix, std::string_view* strWithoutSuffix = nullptr);

	// split str on delimiter; empty trailing segments are kept
	std::vector<std::string_view> split(std::string_view str, char delimiter);
}; // namespace utils::str
