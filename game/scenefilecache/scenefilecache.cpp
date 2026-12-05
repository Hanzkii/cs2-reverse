#include "scenefilecache.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace cs2::scenefilecache {

std::string CSceneFileCache::NormalizeScenePath(const char* filename) {
    if (filename == nullptr) {
        return {};
    }
    std::string out(filename);
    for (char& ch : out) {
        if (ch == '\\') {
            ch = '/';
        } else {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
    }
    return out;
}

void CSceneFileCache::RegisterScene(
    const char* filename,
    std::uint32_t crc,
    const std::vector<std::uint8_t>& payload) {
    const std::string key = NormalizeScenePath(filename);
    if (key.empty()) {
        return;
    }

    CachedScenePayload record{};
    record.scene_path = key;
    record.entry.crc = crc;
    record.entry.data_offset = 0;
    record.entry.data_size = static_cast<std::uint32_t>(payload.size());
    record.entry.summary_offset = 0;
    record.data = payload;
    scenes_[key] = std::move(record);
}

std::size_t CSceneFileCache::GetSceneCount() const {
    return scenes_.size();
}

std::size_t CSceneFileCache::GetSceneBufferSize(const char* filename) const {
    const std::string key = NormalizeScenePath(filename);
    const auto it = scenes_.find(key);
    if (it == scenes_.end()) {
        return 0;
    }
    return it->second.data.size();
}

bool CSceneFileCache::GetSceneData(
    const char* filename,
    std::uint8_t* buf,
    std::size_t buf_size) const {
    if (buf == nullptr) {
        return false;
    }
    const std::string key = NormalizeScenePath(filename);
    const auto it = scenes_.find(key);
    if (it == scenes_.end()) {
        return false;
    }
    const auto& payload = it->second.data;
    if (buf_size < payload.size()) {
        return false;
    }
    if (!payload.empty()) {
        std::memcpy(buf, payload.data(), payload.size());
    }
    return true;
}

bool CSceneFileCache::GetSceneCachedData(
    const char* filename,
    SceneImageEntry_t* out_entry) const {
    const std::string key = NormalizeScenePath(filename);
    const auto it = scenes_.find(key);
    if (it == scenes_.end()) {
        return false;
    }
    if (out_entry != nullptr) {
        *out_entry = it->second.entry;
    }
    return true;
}

void CSceneFileCache::Reload() {
    // Cache reload clears stale transient lookup state while preserving preloaded entries.
}

} // namespace cs2::scenefilecache
