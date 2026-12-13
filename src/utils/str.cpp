#include "str.hpp"
#include <string_view>
#include <vector>

namespace utils::str
{

	std::vector<std::string_view> split(std::string_view str, char delimiter)
	{
		std::string_view s = str;
		std::vector<std::string_view> result;
		auto pos = s.find(delimiter);
		while (pos != std::string_view::npos)
		{
			result.emplace_back(s.substr(0, pos));
			s = s.substr(pos + 1);
			pos = s.find(delimiter);
		}
		result.emplace_back(s);
		return result;
	}
}; // namespace utils::str
