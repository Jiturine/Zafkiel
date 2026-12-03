#include "Platform/Filesystem/Filesystem.h"
#include "Core/Base/UUID.h"
#include <cassert>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace Zafkiel
{
namespace
{
Path engineAssetDirectory;
}

void FileSystem::SetEngineAssetDirectory(const Path &directory)
{
    engineAssetDirectory = directory;
}

Path FileSystem::ResolveEngineAssetPath(const Path &path)
{
    if (!engineAssetDirectory.empty() && !path.empty() && !path.is_absolute() && *path.begin() == "assets")
        return engineAssetDirectory / path.lexically_relative("assets");
    return path;
}

bool FileSystem::SaveTextAtomic(const Path &filePath, const std::string &text)
{
    if (filePath.empty()) return false;
    std::error_code error;
    const auto parent = filePath.parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent, error);
    if (error)
    {
        Log::Error("Cannot create save directory '{}': {}", parent.string(), error.message());
        return false;
    }
    const Path temporary = filePath.string() + ".tmp-" + std::to_string(static_cast<uint64>(UUID{}));
    {
        std::ofstream stream(temporary, std::ios::binary | std::ios::trunc);
        if (stream)
        {
            stream.write(text.data(), text.size());
            stream.flush();
            stream.close();
        }
        if (!stream)
        {
            Log::Error("Failed to write save file: {}", filePath.string());
            std::filesystem::remove(temporary, error);
            return false;
        }
    }
#ifdef _WIN32
    if (!MoveFileExW(temporary.c_str(), filePath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        error = std::error_code(GetLastError(), std::system_category());
#else
    std::filesystem::rename(temporary, filePath, error);
#endif
    if (!error) return true;
    Log::Error("Cannot replace save file '{}': {}", filePath.string(), error.message());
    std::filesystem::remove(temporary, error);
    return false;
}

ScopedBuffer FileSystem::ReadBytes(const Path &filePath)
{
    std::ifstream stream(filePath, std::ios::binary);
    if (!stream.is_open())
    {
        Log::Error("Failed to open file: {}", filePath.string().c_str());
        return {};
    }

    stream.seekg(0, std::ios::end);
    std::streampos end = stream.tellg();
    stream.seekg(0, std::ios::beg);
    uint32 size = end - stream.tellg();
    if (size == 0)
    {
        stream.close();
        return {};
    }

    ScopedBuffer buffer(size);
    stream.read(buffer.Data<char>(), size);
    stream.close();
    return MoveTemp(buffer);
}

std::string FileSystem::ReadText(const Path &filePath)
{
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open())
    {
        Log::Error("Failed to open file: {}", filePath.string().c_str());
    }
    return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

std::vector<Path> FileSystem::GetFiles(const Path &directory, const Path &extension)
{
    std::vector<Path> files;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(directory))
    {
        if (entry.is_regular_file() && entry.path().extension() == extension)
        {
            files.push_back(entry.path());
        }
    }
    return files;
}

void FileSystem::SaveText(const Path &filePath, const std::string &text)
{
    std::filesystem::create_directories(filePath.parent_path());
    std::ofstream file(filePath);
    if (!file)
    {
        Log::Error("Failed to open file: {}", filePath.string());
    }
    file << text;
}

void FileSystem::SaveBytes(const Path &filePath, const std::vector<uint8> &data)
{
    std::filesystem::create_directories(filePath.parent_path());
    std::ofstream file(filePath, std::ios::binary);
    if (!file)
    {
        Log::Error("Failed to open file: {}", filePath.string());
    }
    file.write(reinterpret_cast<const char *>(data.data()), data.size());
}
}
