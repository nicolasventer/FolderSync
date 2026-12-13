#pragma once

#include <filesystem>
#include <string>
#include <vector>

// glob matcher with *, ?, and ** support; pattern is normalized to absolute on construction
class GlobMatcher
{
public:
	explicit GlobMatcher(const std::filesystem::path& pattern);
	explicit GlobMatcher(const std::string& pattern);

	// true when path matches the stored pattern
	[[nodiscard]] bool match(const std::filesystem::path& path) const;

	[[nodiscard]] const std::filesystem::path& getAbsolutePattern() const;

	friend bool operator<(const GlobMatcher& lhs, const GlobMatcher& rhs);

private:
	// absolute pattern; used as std::map<GlobMatcher, ...> key (ordered via operator<)
	std::filesystem::path absolutePattern;
	// pattern split into path segments for matching
	std::vector<std::string> splitPattern;
};
