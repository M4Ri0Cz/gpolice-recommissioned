#pragma once
#include <filesystem>
#include <string>
namespace woj::mission {
// Preserve native path bytes/code units; only the ASCII suffix is converted.
inline std::filesystem::path crash_log_path(std::filesystem::path config) {
    if(!config.empty())config += ".crash.log";
    return config;
}
// Main-thread publication; the fatal-signal path never calls GL or allocates.
void install_crash_log(const std::filesystem::path& path);
// Pass a string literal for the current main-thread operation.
void crash_operation(const char* literal);
void crash_window(const std::string& text);
void crash_launch(const std::string& text);
void crash_activity(const std::string& text);
void graphics_diagnostic(const std::string& text);
void log_fatal_error(const char* text);
}
