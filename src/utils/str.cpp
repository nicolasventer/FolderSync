#include "str.hpp"
#include <string>
#include <string_view>
#include <vector>

namespace utils::str
{
	bool bStartWith(std::string_view str, std::string_view prefix, std::string_view* strWithoutPrefix)
	{
		if (str.size() < prefix.size()) return false;
		const bool result = str.starts_with(prefix);
		if (result && (strWithoutPrefix != nullptr)) *strWithoutPrefix = str.substr(prefix.size());
		return result;
	}

	bool bEndWith(std::string_view str, std::string_view suffix, std::string_view* strWithoutSuffix)
	{
		if (str.size() < suffix.size()) return false;
		const bool result = str.ends_with(suffix);
		if (result && (strWithoutSuffix != nullptr)) *strWithoutSuffix = str.substr(0, str.size() - suffix.size());
		return result;
	}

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

	std::string quotePath(std::string_view path)
	{
		std::string result;
		result.reserve(path.size() + 2);
		result.push_back('"');
		for (const char character : path)
		{
			if (character == '"') result += "\\\"";
			else result.push_back(character);
		}
		result.push_back('"');
		return result;
	}
}; // namespace utils::str
