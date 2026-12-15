#include "file.hpp"
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <ios>
#include <string>

namespace utils::file
{
	namespace fs = std::filesystem;

	bool tryReadFile(const fs::path& path, std::string& content)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file) return false;

		file.seekg(0, std::ios::end);
		const auto size = file.tellg();
		file.seekg(0, std::ios::beg);

		content.resize(static_cast<size_t>(size));
		file.read(content.data(), static_cast<std::streamsize>(size));
		return true;
	}

	bool isTextFile(const fs::path& path)
	{
		std::ifstream file(path, std::ios::binary);
		if (!file) return false;

		char buffer[4096];
		while (file)
		{
			file.read(buffer, static_cast<std::streamsize>(sizeof(buffer)));
			const auto count = file.gcount();
			for (std::streamsize i = 0; i < count; ++i)
				if (buffer[static_cast<std::size_t>(i)] == '\0') return false;
		}
		return true;
	}

	bool contentsEqual(const fs::path& left, const fs::path& right)
	{
		std::string leftContent;
		std::string rightContent;
		if (!tryReadFile(left, leftContent) || !tryReadFile(right, rightContent)) return false;
		return leftContent == rightContent;
	}
} // namespace utils::file
