#include "string_table.hpp"

#include <algorithm>
#include <cstring>
#include <memory>

namespace cs2::engine2 {

CBitReader::CBitReader(const std::uint8_t* data, std::int32_t byte_len) noexcept
    : data_(data),
      data_bytes_(byte_len > 0 ? byte_len : 0),
      total_bits_(data_bytes_ * 8) {}

std::uint32_t CBitReader::ReadOneBit() noexcept {
    if (total_bits_ - cur_bit_ < 1) {
        overflow_ = true;
        return 0;
    }
    const std::uint8_t byte = data_[cur_bit_ >> 3];
    const std::uint32_t bit = static_cast<std::uint32_t>(byte >> (cur_bit_ & 7)) & 1u;
    ++cur_bit_;
    return bit;
}

std::uint32_t CBitReader::ReadUBits(std::int32_t num_bits) noexcept {
    if (num_bits <= 0 || num_bits > 32) {
        return 0;
    }
    if (total_bits_ < cur_bit_ + num_bits) {
        cur_bit_ = total_bits_;
        overflow_ = true;
        return 0;
    }
    std::uint32_t result = 0;
    for (std::int32_t i = 0; i < num_bits; ++i) {
        const std::uint32_t b = (static_cast<std::uint32_t>(data_[cur_bit_ >> 3]) >> (cur_bit_ & 7)) & 1u;
        result |= (b << i);
        ++cur_bit_;
    }
    return result;
}

std::uint32_t CBitReader::ReadVarUInt32() noexcept {
    std::uint32_t result = 0;
    for (int i = 0; i < 5; ++i) {
        const std::uint32_t byte = ReadUBits(8);
        if (overflow_) {
            return result;
        }
        result |= (byte & 0x7fu) << (i * 7);
        if ((byte & 0x80u) == 0) {
            return result;
        }
    }
    return result;
}

std::uint32_t CBitReader::ReadUBitVar() noexcept {
    // 6-bit prefix varint matching FUN_180106ee0 / FUN_180401400 (engine2.dll @ 0x180106ee0)
    const std::uint32_t ret = ReadUBits(6);
    switch (ret & 0x30u) {
        case 0x10u:
            return (ret & 0x0fu) | (ReadUBits(4) << 4);
        case 0x20u:
            return (ret & 0x0fu) | (ReadUBits(8) << 4);
        case 0x30u:
            return (ret & 0x0fu) | (ReadUBits(28) << 4);
        default:
            return ret;
    }
}

std::string CBitReader::ReadString(std::size_t max_len) {
    std::string out;
    while (out.size() < max_len) {
        const char ch = static_cast<char>(ReadUBits(8));
        if (overflow_ || ch == '\0') {
            break;
        }
        out.push_back(ch);
    }
    return out;
}

bool CBitReader::ReadBytes(std::uint8_t* dst, std::int32_t num_bytes) noexcept {
    if (num_bytes <= 0) {
        return true;
    }
    for (std::int32_t i = 0; i < num_bytes; ++i) {
        const std::uint8_t b = static_cast<std::uint8_t>(ReadUBits(8));
        if (overflow_) {
            return false;
        }
        if (dst != nullptr) {
            dst[i] = b;
        }
    }
    return true;
}

bool CBitReader::ReadBits(std::uint8_t* dst, std::int32_t num_bits) noexcept {
    if (num_bits <= 0) {
        return true;
    }
    const std::int32_t full_bytes = num_bits >> 3;
    const std::int32_t rem_bits = num_bits & 7;
    if (!ReadBytes(dst, full_bytes)) {
        return false;
    }
    if (rem_bits > 0) {
        const std::uint8_t tail = static_cast<std::uint8_t>(ReadUBits(rem_bits));
        if (overflow_) {
            return false;
        }
        if (dst != nullptr) {
            dst[full_bytes] = tail;
        }
    }
    return true;
}

bool CNetworkStringTableItem::SetUserData(std::int32_t tick, const void* data, std::int32_t length, bool force) {
    if (length < 0 || length > STRINGTABLE_MAX_USERDATA_BYTES) {
        return false;
    }
    if (length == 0 && user_data.empty()) {
        return false;
    }
    if (!force && !user_data.empty() && static_cast<std::int32_t>(user_data.size()) == length && data != nullptr) {
        if (std::memcmp(user_data.data(), data, static_cast<std::size_t>(length)) == 0) {
            return false;
        }
    }
    if (length == 0) {
        user_data.clear();
    } else {
        user_data.resize(static_cast<std::size_t>(length));
        if (data != nullptr) {
            std::memcpy(user_data.data(), data, static_cast<std::size_t>(length));
        }
    }
    tick_changed = tick;
    return true;
}

CNetworkStringTable::CNetworkStringTable(std::int32_t table_id, const StringTableCreateDesc& desc)
    : table_id_(table_id),
      name_(desc.name != nullptr ? desc.name : ""),
      flags_(desc.flags),
      user_data_size_(desc.user_data_size),
      user_data_size_bits_(desc.user_data_size_bits),
      using_varint_bitcounts_(desc.using_varint_bitcounts),
      user_data_fixed_size_(desc.user_data_size != 0) {}

std::int32_t CNetworkStringTable::AddString(bool /*is_server*/, const char* value, const void* user_data, std::int32_t user_data_len) {
    if (value == nullptr) {
        return -1;
    }
    const auto it = lookup_.find(value);
    if (it != lookup_.end()) {
        if (user_data != nullptr && user_data_len > 0) {
            items_[static_cast<std::size_t>(it->second)].SetUserData(tick_count_, user_data, user_data_len);
        }
        return it->second;
    }
    const std::int32_t idx = static_cast<std::int32_t>(items_.size());
    CNetworkStringTableItem item;
    item.key = value;
    if (user_data != nullptr && user_data_len > 0) {
        item.SetUserData(tick_count_, user_data, user_data_len, true);
    }
    items_.push_back(std::move(item));
    lookup_.emplace(value, idx);
    return idx;
}

const char* CNetworkStringTable::GetString(std::int32_t index) const noexcept {
    if (index < 0 || index >= GetNumStrings()) {
        return nullptr;
    }
    return items_[static_cast<std::size_t>(index)].key.c_str();
}

bool CNetworkStringTable::SetStringUserData(std::int32_t index, const void* user_data, std::int32_t length) {
    if (index < 0 || index >= GetNumStrings()) {
        return false;
    }
    return items_[static_cast<std::size_t>(index)].SetUserData(tick_count_, user_data, length);
}

std::uint32_t CNetworkStringTable::ReadUserDataSize(CBitReader& reader) const noexcept {
    if (using_varint_bitcounts_) {
        return reader.ReadUBitVar();
    }
    return reader.ReadUBits(17);
}

bool CNetworkStringTable::ParseUpdate(CBitReader& reader, std::int32_t num_entries, const UserDataDecompressFn& decompress_fn) {
    std::array<std::array<char, STRINGTABLE_HISTORY_STRIDE>, STRINGTABLE_HISTORY_COUNT> history{};
    std::int32_t history_head = 0;
    std::int32_t history_count = 0;
    std::int32_t entry_index = -1;

    for (std::int32_t i = 0; i < num_entries; ++i) {
        const std::uint32_t inc = reader.ReadOneBit();
        if (inc != 0) {
            ++entry_index;
        } else {
            entry_index += static_cast<std::int32_t>(reader.ReadVarUInt32()) + 2;
        }
        if (entry_index < 0 || reader.IsOverflowed()) {
            return false;
        }

        std::string key;
        const std::uint32_t has_key = reader.ReadOneBit();
        if (has_key != 0) {
            const std::uint32_t use_history = reader.ReadOneBit();
            if (use_history == 0) {
                key = reader.ReadString();
            } else {
                const std::uint32_t hist_idx = reader.ReadUBits(5);
                const std::uint32_t substr_len = reader.ReadUBits(5);
                const std::int32_t slot = ((history_head - history_count) + static_cast<std::int32_t>(STRINGTABLE_HISTORY_COUNT) + static_cast<std::int32_t>(hist_idx)) & 31;
                const char* base_str = history[static_cast<std::size_t>(slot)].data();
                const std::size_t safe_len = std::min<std::size_t>(substr_len, strnlen(base_str, STRINGTABLE_HISTORY_STRIDE - 1));
                key.assign(base_str, safe_len);
                key.append(reader.ReadString());
            }
        }

        std::vector<std::uint8_t> userdata;
        const std::uint32_t has_userdata = reader.ReadOneBit();
        if (has_userdata != 0) {
            if (user_data_fixed_size_) {
                if (user_data_size_ * 8 < user_data_size_bits_) {
                    return false;
                }
                if (user_data_size_ > 0) {
                    userdata.resize(static_cast<std::size_t>(user_data_size_), 0);
                    if (!reader.ReadBits(userdata.data(), user_data_size_bits_)) {
                        return false;
                    }
                }
            } else {
                bool compressed = false;
                if ((flags_ & STRINGTABLE_FLAG_USERDATA_COMPRESSED) != 0) {
                    compressed = reader.ReadOneBit() != 0;
                }
                const std::uint32_t byte_len = ReadUserDataSize(reader);
                if (byte_len > static_cast<std::uint32_t>(STRINGTABLE_MAX_USERDATA_BYTES)) {
                    return false;
                }
                if (byte_len > 0) {
                    userdata.resize(byte_len);
                    if (!reader.ReadBytes(userdata.data(), static_cast<std::int32_t>(byte_len))) {
                        return false;
                    }
                }
                if (compressed) {
                    if (!decompress_fn) {
                        return false;
                    }
                    std::vector<std::uint8_t> uncompressed;
                    if (!decompress_fn(userdata.data(), userdata.size(), uncompressed)) {
                        return false;
                    }
                    userdata = std::move(uncompressed);
                }
            }
        }

        const char* applied_str = "";
        if (entry_index < GetNumStrings()) {
            if (!userdata.empty()) {
                SetStringUserData(entry_index, userdata.data(), static_cast<std::int32_t>(userdata.size()));
            }
            const char* existing = GetString(entry_index);
            if (existing != nullptr) {
                applied_str = existing;
            }
        } else {
            const std::int32_t added = AddString(true, key.c_str(), userdata.empty() ? nullptr : userdata.data(), static_cast<std::int32_t>(userdata.size()));
            if (added >= 0) {
                const char* s = GetString(added);
                if (s != nullptr) {
                    applied_str = s;
                }
            }
        }

        auto& hist_slot = history[static_cast<std::size_t>(history_head)];
        const std::size_t copy_len = std::min<std::size_t>(std::strlen(applied_str), STRINGTABLE_HISTORY_STRIDE - 1);
        std::memcpy(hist_slot.data(), applied_str, copy_len);
        hist_slot[copy_len] = '\0';
        if (history_count < static_cast<std::int32_t>(STRINGTABLE_HISTORY_COUNT)) {
            ++history_count;
        }
        history_head = (history_head + 1) & 31;
    }
    return !reader.IsOverflowed();
}

CNetworkStringTable* CNetworkStringTableContainer::CreateStringTable(const StringTableCreateDesc& desc) {
    if (desc.name == nullptr || !allow_creation_) {
        return nullptr;
    }
    if (FindTable(desc.name) != nullptr) {
        return nullptr;
    }
    if (!desc.using_varint_bitcounts) {
        if (desc.user_data_size_bits > STRINGTABLE_MAX_FIXED_USERDATA_BITS ||
            desc.user_data_size > STRINGTABLE_MAX_FIXED_USERDATA_BYTES) {
            return nullptr;
        }
    }
    const std::int32_t id = static_cast<std::int32_t>(tables_.size());
    auto table = std::make_unique<CNetworkStringTable>(id, desc);
    CNetworkStringTable* raw = table.get();
    name_to_index_.emplace(desc.name, tables_.size());
    tables_.push_back(std::move(table));
    return raw;
}

CNetworkStringTable* CNetworkStringTableContainer::FindTable(const char* name) const noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    const auto it = name_to_index_.find(name);
    if (it == name_to_index_.end()) {
        return nullptr;
    }
    return tables_[it->second].get();
}

void CNetworkStringTableContainer::RemoveAllTables() noexcept {
    tables_.clear();
    name_to_index_.clear();
}

} // namespace cs2::engine2
