#pragma once

// ============================================================================
// Source 2 FileSystem Implementation Header (filesystem_stdio.dll)
// Provenance:
//   CreateInterface:           filesystem_stdio.dll @ 0x18011c2e0
//   BinaryProperties_GetValue: filesystem_stdio.dll @ 0x18006c560
//   ExtractModuleMetadata:     filesystem_stdio.dll @ 0x18006c9d0
//   GetResourceManifests:      filesystem_stdio.dll @ 0x1801231a0
//   InstallSchemaBindings:     filesystem_stdio.dll @ 0x1801233f0
// ============================================================================

#include "../../sdk/include/filesystem_stdio/ifilesystem.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::filesystem {

struct MountedSearchPath {
    std::string path;
    std::string path_id;
    bool is_vpk{false};
};

struct VirtualFileHandle {
    std::vector<std::uint8_t> data;
    std::size_t cursor{0};
};

class CBaseFileSystem final : public IFileSystem {
public:
    CBaseFileSystem() noexcept = default;
    ~CBaseFileSystem() override = default;

    void MountVirtualFile(const char* path_id, const char* relative_path, std::vector<std::uint8_t> payload);

    void AddSearchPath(const char* path, const char* path_id, SearchPathAdd_t add_type) override;
    bool RemoveSearchPath(const char* path, const char* path_id) override;
    bool FileExists(const char* filename, const char* path_id) const override;
    FileHandle_t Open(const char* filename, const char* options, const char* path_id) override;
    void Close(FileHandle_t file) override;
    std::size_t Read(void* output, std::size_t size, FileHandle_t file) override;
    std::size_t Size(FileHandle_t file) const override;

private:
    static std::string NormalizeKey(const char* path_id, const char* filename);

    std::vector<MountedSearchPath> search_paths_;
    std::unordered_map<std::string, std::vector<std::uint8_t>> vpk_files_;
    std::vector<std::unique_ptr<VirtualFileHandle>> open_handles_;
};

} // namespace cs2::filesystem
