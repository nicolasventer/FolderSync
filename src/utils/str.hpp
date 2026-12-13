#pragma once

#include <string_view>
#include <vector>

namespace utils::str
{

	// split str on delimiter; empty trailing segments are kept
	std::vector<std::string_view> split(std::string_view str, char delimiter);

}; // namespace utils::str
