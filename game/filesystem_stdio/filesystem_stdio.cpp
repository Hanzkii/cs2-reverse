#include "filesystem_stdio.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace cs2::filesystem {

std::string CBaseFileSystem::NormalizeKey(const char* path_id, const char* filename) {
    std::string key;
    if (path_id != nullptr && path_id[0] != '\0') {
        key += path_id;
        key += ':';
    }
    if (filename != nullptr) {
        key += filename;
    }
    for (char& ch : key) {
        if (ch == '\\') {
            ch = '/';
        } else {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
    }
    return key;
}

void CBaseFileSystem::MountVirtualFile(
    const char* path_id,
    const char* relative_path,
    std::vector<std::uint8_t> payload) {
    const std::string key = NormalizeKey(path_id, relative_path);
    vpk_files_[key] = std::move(payload);
}

void CBaseFileSystem::AddSearchPath(const char* path, const char* path_id, SearchPathAdd_t add_type) {
    if (path == nullptr) {
        return;
    }
    MountedSearchPath entry{};
    entry.path = path;
    entry.path_id = (path_id != nullptr) ? path_id : "GAME";
    entry.is_vpk = entry.path.find(".vpk") != std::string::npos;

    if (add_type == SearchPathAdd_t::PATH_ADD_TO_HEAD) {
        search_paths_.insert(search_paths_.begin(), std::move(entry));
    } else {
        search_paths_.push_back(std::move(entry));
    }
}

bool CBaseFileSystem::RemoveSearchPath(const char* path, const char* path_id) {
    if (path == nullptr) {
        return false;
    }
    const std::string target_id = (path_id != nullptr) ? path_id : "GAME";
    const auto old_size = search_paths_.size();
    search_paths_.erase(
        std::remove_if(search_paths_.begin(), search_paths_.end(),
            [&](const MountedSearchPath& item) {
                return item.path == path && item.path_id == target_id;
            }),
        search_paths_.end());
    return search_paths_.size() != old_size;
}

bool CBaseFileSystem::FileExists(const char* filename, const char* path_id) const {
    if (filename == nullptr) {
        return false;
    }
    return vpk_files_.find(NormalizeKey(path_id, filename)) != vpk_files_.end();
}

FileHandle_t CBaseFileSystem::Open(const char* filename, const char* /*options*/, const char* path_id) {
    if (filename == nullptr) {
        return nullptr;
    }
    const auto it = vpk_files_.find(NormalizeKey(path_id, filename));
    if (it == vpk_files_.end()) {
        return nullptr;
    }
    auto handle = std::make_unique<VirtualFileHandle>();
    handle->data = it->second;
    handle->cursor = 0;
    FileHandle_t raw = handle.get();
    open_handles_.push_back(std::move(handle));
    return raw;
}

void CBaseFileSystem::Close(FileHandle_t file) {
    open_handles_.erase(
        std::remove_if(open_handles_.begin(), open_handles_.end(),
            [file](const std::unique_ptr<VirtualFileHandle>& h) { return h.get() == file; }),
        open_handles_.end());
}

std::size_t CBaseFileSystem::Read(void* output, std::size_t size, FileHandle_t file) {
    if (output == nullptr || file == nullptr || size == 0) {
        return 0;
    }
    auto* handle = static_cast<VirtualFileHandle*>(file);
    if (handle->cursor >= handle->data.size()) {
        return 0;
    }
    const std::size_t avail = handle->data.size() - handle->cursor;
    const std::size_t to_read = std::min(avail, size);
    std::memcpy(output, handle->data.data() + handle->cursor, to_read);
    handle->cursor += to_read;
    return to_read;
}

std::size_t CBaseFileSystem::Size(FileHandle_t file) const {
    if (file == nullptr) {
        return 0;
    }
    const auto* handle = static_cast<const VirtualFileHandle*>(file);
    return handle->data.size();
}

} // namespace cs2::filesystem
