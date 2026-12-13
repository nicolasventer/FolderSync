#pragma once

#include "Config.hpp"
#include "SavedConfig.hpp"
#include <filesystem>
#include <optional>

std::optional<Config> parseConfig(int argc, char* argv[], int& outExitCode);

std::filesystem::path getConfigPath(bool bGlobal);

void editConfig(const Config& config);

std::optional<SavedConfig> readConfig(bool bLocal, bool& outbGlobal);

void configSavedConfig(const Config& config, SavedConfig& savedConfig, const std::filesystem::path& initialCwd);

void writeSavedConfig(bool bGlobal, const SavedConfig& savedConfig);

void sync(const Config& config, SavedConfig& savedConfig);
