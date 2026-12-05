#pragma once

// ============================================================================
// Source 2 FileSystem SDK Interface (filesystem_stdio.dll)
// Target Binary: filesystem_stdio.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace cs2::filesystem {

inline constexpr const char* FILESYSTEM_INTERFACE_VERSION = "VFileSystem017";

enum class SearchPathAdd_t : std::uint32_t {
    PATH_ADD_TO_HEAD = 0,
    PATH_ADD_TO_TAIL = 1
};

using FileHandle_t = void*;

/// Pure virtual interface for Source 2 `VFileSystem017` (`filesystem_stdio.dll`).
class IFileSystem {
public:
    virtual ~IFileSystem() = default;

    /// Adds a physical directory or `.vpk` archive search path under a path ID.
    virtual void AddSearchPath(const char* path, const char* path_id, SearchPathAdd_t add_type) = 0;

    /// Removes a previously mounted search path.
    virtual bool RemoveSearchPath(const char* path, const char* path_id) = 0;

    /// Checks whether a file exists in mounted `.vpk` archives or search paths.
    virtual bool FileExists(const char* filename, const char* path_id) const = 0;

    /// Opens a file handle for read/write/streaming.
    virtual FileHandle_t Open(const char* filename, const char* options, const char* path_id) = 0;

    /// Closes an open file handle.
    virtual void Close(FileHandle_t file) = 0;

    /// Reads up to `size` bytes from an open file handle.
    virtual std::size_t Read(void* output, std::size_t size, FileHandle_t file) = 0;

    /// Returns the total byte size of an open file handle.
    virtual std::size_t Size(FileHandle_t file) const = 0;
};

} // namespace cs2::filesystem
