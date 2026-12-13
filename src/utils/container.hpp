#pragma once

#include <algorithm>
#include <sstream>
#include <string>

namespace utils::container
{
	// true when container contains value (linear search)
	template <typename Container, typename Value> bool contains(const Container& container, const Value& value)
	{
		const auto itEnd = std::end(container);
		return std::find(std::begin(container), itEnd, value) != itEnd;
	}

	template <typename Container, typename Separator> std::string join(const Container& container, const Separator& separator)
	{
		if (std::empty(container)) return "";
		std::ostringstream oss;
		auto it = std::begin(container);
		oss << *it;
		++it;
		for (; it != std::end(container); ++it)
		{
			oss << separator;
			oss << *it;
		}
		return oss.str();
	}
} // namespace utils::container
