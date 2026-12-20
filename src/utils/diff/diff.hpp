#pragma once

#include <string>
#include <vector>

namespace utils::diff
{
	// Combine strings into one result.
	// A word is a maximal run of letters or digits; every other character is a separator.
	// Diff the strings word by word. Keep tokens that are common to every string.
	// Replace each unmatched word with X, using the longest unmatched span.
	// Keep a separator when it is common, including extra separators on only one string.
	// Replace a differing separator with X.
	// Empty input returns ""; a single string is returned unchanged.
	// Examples:
	//   ["hello", "hello world"] -> "hello XXXXX"
	//   ["file1.txt", "file2.txt"] -> "XXXXX.txt"
	//   ["src/a.cpp", "src/bb.cpp"] -> "src/XX.cpp"
	//   ["hello world", "hello-world"] -> "helloXworld"
	std::string combineCommon(const std::vector<std::string>& strings);
} // namespace utils::diff
