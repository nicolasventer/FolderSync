#pragma once

#include "Config.hpp"
#include "SavedConfig.hpp"
#include <filesystem>
#include <optional>

std::optional<Config> parseConfig(int argc, char* argv[], int& outExitCode);

std::filesystem::path getConfigPath(bool bGlobal);

std::filesystem::path resolveConfigPath(bool bLocal, bool& bGlobal);

void editConfig(const Config& config);

std::optional<SavedConfig> readConfig(bool bLocal, bool& outbGlobal);

bool configSavedConfig(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd);

void writeSavedConfig(const Config& config, const SavedConfig& savedConfig, bool bLog);
