#pragma once
// ExplorerDiagnostics for Linux (the MiSTer hybrid build): the session log only, logs/session.log beside GameData,
// rewritten at every start. No crash dumps. MiSTer port, WindyCityJess 2026-12-12.
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <string>
#include "ExplorerVersion.h"
#include <windows.h>

namespace ExplorerDiagnostics {
inline std::filesystem::path root, folder;
inline bool active = false, hadError = false;
inline char context[1024] = "Starting up";
inline std::FILE* logFile = nullptr;
inline std::mutex lock;

inline std::string utf8(const std::wstring& text) {
    std::string out;
    for (wchar_t c : text) {
        unsigned u = unsigned(c);
        if (u < 0x80) out += char(u);
        else if (u < 0x800) { out += char(0xC0 | (u >> 6)); out += char(0x80 | (u & 63)); }
        else { out += char(0xE0 | (u >> 12)); out += char(0x80 | ((u >> 6) & 63)); out += char(0x80 | (u & 63)); }
    }
    return out;
}
inline std::string stamp() {
    std::time_t t = std::time(nullptr); char b[32]; std::strftime(b, sizeof b, "%H:%M:%S", std::localtime(&t)); return b;
}
inline void write(const std::string& line) {
    std::lock_guard g(lock);
    std::fprintf(stderr, "%s\n", line.c_str());
    if (logFile) { std::fprintf(logFile, "%s %s\n", stamp().c_str(), line.c_str()); std::fflush(logFile); }
}
inline void event(const std::string& text) { write(text); }
inline void error(const std::string& text) { hadError = true; write("ERROR " + text); }
inline void note(const std::string& state, const std::string& where) {
    std::snprintf(context, sizeof context, "%s", where.c_str()); write(where + ": " + state);
}
inline void start(const std::filesystem::path& gameRoot, const std::wstring& commandLine) {
    root = gameRoot; folder = gameRoot / "logs"; std::error_code ec; std::filesystem::create_directories(folder, ec);
    logFile = std::fopen((folder / "session.log").c_str(), "w"); active = true;
    write(std::string("Alien Trilogy (MiSTer) ") + utf8(TrilogyVersion) + " " + utf8(commandLine));
}
inline void finish(int code) {
    write("exit " + std::to_string(code));
    if (logFile) { std::fclose(logFile); logFile = nullptr; }
    active = false;
}
}
