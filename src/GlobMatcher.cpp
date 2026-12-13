#include "GlobMatcher.hpp"
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace detail
{
	// split a path into string segments
	static std::vector<std::string> split(const fs::path& p)
	{
		std::vector<std::string> out;
		for (const auto& part : p) out.push_back(part.string());
		return out;
	}

	// match one path segment with * and ? wildcards
	static bool matchSegment(const std::string& pat, const std::string& str)
	{
		size_t p = 0;
		size_t s = 0;
		size_t star = std::string::npos;
		size_t match = 0;

		while (s < str.size())
		{
			if (p < pat.size() && (pat[p] == '?' || pat[p] == str[s]))
			{
				++p;
				++s;
			}
			else if (p < pat.size() && pat[p] == '*')
			{
				star = p++;
				match = s;
			}
			else if (star != std::string::npos)
			{
				p = star + 1;
				s = ++match;
			}
			else
			{
				return false;
			}
		}

		while (p < pat.size() && pat[p] == '*') ++p;

		return p == pat.size();
	}
} // namespace detail

GlobMatcher::GlobMatcher(const std::filesystem::path& pattern) :
	// directories match recursively (** appended)
	absolutePattern(std::filesystem::absolute(std::filesystem::is_directory(pattern) ? pattern / "**" : pattern)),
	splitPattern(detail::split(absolutePattern))
{
}

GlobMatcher::GlobMatcher(const std::string& pattern) : GlobMatcher(fs::path(pattern)) {}

bool GlobMatcher::match(const std::filesystem::path& path) const
{
	const auto& pat = splitPattern;
	auto str = detail::split(fs::absolute(path));

	size_t pi = 0;
	size_t si = 0;

	size_t lastStarPi = std::string::npos;
	size_t lastStarSi = std::string::npos;

	while (si < str.size())
	{
		// ** matches zero or more segments
		if (pi < pat.size() && pat[pi] == "**")
		{
			lastStarPi = pi;
			lastStarSi = si;
			++pi;
			continue;
		}

		// match current segment with * and ?
		if (pi < pat.size() && detail::matchSegment(pat[pi], str[si]))
		{
			++pi;
			++si;
			continue;
		}

		// backtrack to the last ** and consume one more segment
		if (lastStarPi != std::string::npos)
		{
			pi = lastStarPi + 1;
			si = ++lastStarSi;
			continue;
		}

		return false;
	}

	// skip trailing ** at end of pattern
	while (pi < pat.size() && pat[pi] == "**") ++pi;

	return pi == pat.size();
}

const fs::path& GlobMatcher::getAbsolutePattern() const { return absolutePattern; }

bool operator<(const GlobMatcher& lhs, const GlobMatcher& rhs) { return lhs.absolutePattern < rhs.absolutePattern; }
