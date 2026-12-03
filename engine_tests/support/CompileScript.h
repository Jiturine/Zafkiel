#pragma once
#include <SDL3/SDL_process.h>
#include <filesystem>
#include <string>

inline bool CompileTestScript(const std::filesystem::path &core,
                              const std::filesystem::path &output,
                              const std::filesystem::path &source)
{
    const auto reference = "-r:" + core.string();
    const auto destination = "-out:" + output.string();
    const auto input = source.string();
    const char *arguments[] = {ZAFKIEL_CSC_PATH, "-target:library", reference.c_str(),
                               destination.c_str(), input.c_str(), nullptr};
    auto *process = SDL_CreateProcess(arguments, false);
    int exitCode = -1;
    const bool passed = process && SDL_WaitProcess(process, true, &exitCode) && exitCode == 0;
    if (process) SDL_DestroyProcess(process);
    return passed;
}
