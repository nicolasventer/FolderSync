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

} // namespace utils::file
