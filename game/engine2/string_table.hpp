#pragma once

// ============================================================================
// Source 2 Network StringTable & Bitstream Decoder (engine2.dll)
// Build: CS2 Build 27215354
// Provenance:
//   CNetworkStringTable::ReadUserDataSize:            engine2.dll @ 0x180106ee0
//   CNetworkStringTableClient::ParseUpdate:           engine2.dll @ 0x1801072c0
//   CNetworkStringTable::AddString:                   engine2.dll @ 0x180107fc0
//   CNetworkStringTableContainer::CreateStringTable:  engine2.dll @ 0x180109510
//   CNetworkStringTableItem::SetUserData:             engine2.dll @ 0x18010cd30
// ============================================================================

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::engine2 {

inline constexpr std::int32_t STRINGTABLE_MAX_USERDATA_BYTES = 0x138800;       // 1,280,000 (engine2.dll @ 0x1801072c0 / 0x18010cd30)
inline constexpr std::int32_t STRINGTABLE_LARGE_USERDATA_WARN = 100000;      // engine2.dll @ 0x18010cd30
inline constexpr std::int32_t STRINGTABLE_MAX_FIXED_USERDATA_BITS = 0x11;    // 17 bits (engine2.dll @ 0x180109510)
inline constexpr std::int32_t STRINGTABLE_MAX_FIXED_USERDATA_BYTES = 0x4000; // 16384 (engine2.dll @ 0x180109510)
inline constexpr std::uint32_t STRINGTABLE_FLAG_USERDATA_COMPRESSED = 0x1u;  // engine2.dll @ 0x1801072c0
inline constexpr std::size_t STRINGTABLE_HISTORY_COUNT = 32;
inline constexpr std::size_t STRINGTABLE_HISTORY_STRIDE = 32;

/// LSB-first bitstream reader matching Source 2 bf_read (engine2.dll @ 0x180106ee0 / 0x1801072c0).
class CBitReader {
public:
    CBitReader(const std::uint8_t* data, std::int32_t byte_len) noexcept;

    std::uint32_t ReadUBits(std::int32_t num_bits) noexcept;
    std::uint32_t ReadOneBit() noexcept;
    std::uint32_t ReadVarUInt32() noexcept;
    std::uint32_t ReadUBitVar() noexcept;
    std::string ReadString(std::size_t max_len = 4096);
    bool ReadBytes(std::uint8_t* dst, std::int32_t num_bytes) noexcept;
    bool ReadBits(std::uint8_t* dst, std::int32_t num_bits) noexcept;

    [[nodiscard]] bool IsOverflowed() const noexcept { return overflow_; }
    [[nodiscard]] std::int32_t GetBitsRemaining() const noexcept { return total_bits_ - cur_bit_; }

private:
    const std::uint8_t* data_{nullptr}; // +0x00
    std::int32_t data_bytes_{0};        // +0x08
    std::int32_t total_bits_{0};        // +0x0c
    std::int32_t cur_bit_{0};           // +0x10
    bool overflow_{false};              // +0x20
};

/// Single entry matching CNetworkStringTableItem (engine2.dll @ 0x18010cd30).
struct CNetworkStringTableItem {
    std::string key;
    std::int32_t tick_changed{0};           // +0x08
    std::vector<std::uint8_t> user_data;    // +0x10 / +0x18

    /// engine2.dll @ 0x18010cd30
    bool SetUserData(std::int32_t tick, const void* data, std::int32_t length, bool force = false);
};

struct StringTableCreateDesc {
    const char* name{nullptr};
    std::int32_t user_data_size{0};
    std::int32_t user_data_size_bits{0};
    std::uint32_t flags{0};
    bool using_varint_bitcounts{false};
};

using UserDataDecompressFn = std::function<bool(const std::uint8_t* src, std::size_t src_len, std::vector<std::uint8_t>& out)>;

/// Clean-room reconstruction of CNetworkStringTable (0x88 bytes, engine2.dll @ 0x180109510).
class CNetworkStringTable {
public:
    explicit CNetworkStringTable(std::int32_t table_id, const StringTableCreateDesc& desc);

    [[nodiscard]] const char* GetTableName() const noexcept { return name_.c_str(); }
    [[nodiscard]] std::int32_t GetTableId() const noexcept { return table_id_; }
    [[nodiscard]] std::int32_t GetNumStrings() const noexcept { return static_cast<std::int32_t>(items_.size()); }

    /// engine2.dll @ 0x180107fc0
    std::int32_t AddString(bool is_server, const char* value, const void* user_data = nullptr, std::int32_t user_data_len = 0);

    const char* GetString(std::int32_t index) const noexcept;
    bool SetStringUserData(std::int32_t index, const void* user_data, std::int32_t length);

    /// engine2.dll @ 0x180106ee0
    std::uint32_t ReadUserDataSize(CBitReader& reader) const noexcept;

    /// engine2.dll @ 0x1801072c0
    bool ParseUpdate(CBitReader& reader, std::int32_t num_entries, const UserDataDecompressFn& decompress_fn = {});

    void SetTick(std::int32_t tick) noexcept { tick_count_ = tick; }
    void SetLocked(bool locked) noexcept { is_locked_ = locked; }

    [[nodiscard]] bool IsUserDataFixedSize() const noexcept { return user_data_fixed_size_; }
    [[nodiscard]] bool IsUsingVarintBitcounts() const noexcept { return using_varint_bitcounts_; }
    [[nodiscard]] std::int32_t GetUserDataSize() const noexcept { return user_data_size_; }
    [[nodiscard]] std::int32_t GetUserDataSizeBits() const noexcept { return user_data_size_bits_; }

private:
    std::int32_t table_id_{0};                  // +0x10
    std::string name_;                          // +0x18
    std::uint32_t flags_{0};                    // +0x28
    std::int32_t tick_count_{0};                // +0x2c
    std::int32_t user_data_size_{0};            // +0x38
    std::int32_t user_data_size_bits_{0};       // +0x3c
    bool using_varint_bitcounts_{false};        // +0x40
    bool is_locked_{false};                     // +0x41
    bool user_data_fixed_size_{false};          // +0x43
    bool log_updates_{false};                   // +0x44
    std::vector<CNetworkStringTableItem> items_;
    std::unordered_map<std::string, std::int32_t> lookup_;
};

/// Clean-room reconstruction of CNetworkStringTableContainer (engine2.dll @ 0x180109510).
class CNetworkStringTableContainer {
public:
    CNetworkStringTableContainer() = default;

    /// engine2.dll @ 0x180109510
    CNetworkStringTable* CreateStringTable(const StringTableCreateDesc& desc);
    CNetworkStringTable* FindTable(const char* name) const noexcept;
    void RemoveAllTables() noexcept;

    void SetAllowCreation(bool allow) noexcept { allow_creation_ = allow; }
    [[nodiscard]] std::size_t GetNumTables() const noexcept { return tables_.size(); }

private:
    bool allow_creation_{true}; // +0x34
    std::vector<std::unique_ptr<CNetworkStringTable>> tables_;
    std::unordered_map<std::string, std::size_t> name_to_index_;
};

} // namespace cs2::engine2
