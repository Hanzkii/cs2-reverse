#pragma once

// ============================================================================
// Source 2 Demo Playback & Recording Subsystem (engine2.dll)
// Build: CS2 Build 27215354
// Provenance:
//   CDemoFile::ReadMessageType:        engine2.dll @ 0x1801ff800
//   CDemoFile::ReadMessage:            engine2.dll @ 0x1801ff920
//   CDemoFile::ReadDemoHeader:         engine2.dll @ 0x180200290
//   CDemoFile::Open:                   engine2.dll @ 0x180200960
//   CDemoPlayer::SkipToTick:           engine2.dll @ 0x180029500
//   CDemoPlayer::InternalReadPacket:   engine2.dll @ 0x18002bc80
//   CDemoPlayer::ReadNextDemoCommand:  engine2.dll @ 0x18002d540
//   CDemoPlayer::OpenDemoFile:         engine2.dll @ 0x180033660
//   CDemoPlayer::StartPlayback:        engine2.dll @ 0x180033c00
//   CDemoRecorder::ParseMessage:       engine2.dll @ 0x180028290
//   CDemoRecorder::WriteNetMessage:    engine2.dll @ 0x180028a90
// ============================================================================

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace cs2::engine2 {

inline constexpr std::array<char, 8> DEMO_FILE_STAMP = {'P', 'B', 'D', 'E', 'M', 'S', '2', '\0'};
inline constexpr std::int32_t DEMO_PROTOCOL_VERSION = 0x65; // 101 (engine2.dll @ 0x180200290)
inline constexpr std::uint32_t DEMO_MAX_UNCOMPRESSED_SIZE = 0x80000000u; // engine2.dll @ 0x1801ff920
inline constexpr std::uint32_t DEMO_SKIP_BACKWARD_FLAG = 0x88000000u;   // engine2.dll @ 0x180029500
inline constexpr std::uint32_t DEMO_SKIP_RANDOM_TICK = 0xfffffffeu;     // engine2.dll @ 0x180029500

enum class EDemoCommands : std::int32_t {
    DEM_Error = -1,
    DEM_Stop = 0,
    DEM_FileHeader = 1,
    DEM_FileInfo = 2,
    DEM_SyncTick = 3,
    DEM_SendTables = 4,
    DEM_ClassInfo = 5,
    DEM_StringTables = 6,
    DEM_Packet = 7,
    DEM_SignonPacket = 8,
    DEM_ConsoleCmd = 9,
    DEM_CustomData = 10,
    DEM_CustomDataCallbacks = 11,
    DEM_UserCmd = 12,
    DEM_FullPacket = 13,
    DEM_SaveGame = 14,
    DEM_SpawnGroups = 15,
    DEM_AnimationData = 16,
    DEM_AnimationHeader = 17,
    DEM_Recovery = 18,
    DEM_IsCompressed = 0x40, // bit 6 (engine2.dll @ 0x1801ff800)
};

#pragma pack(push, 1)
/// 16-byte binary prefix at offset 0 of a .dem file (engine2.dll @ 0x180200290).
struct DemoFilePrefix_t {
    char magic[8]{};
    std::int32_t fileinfo_offset{0};
    std::int32_t spawngroups_offset{0};
};
#pragma pack(pop)
static_assert(sizeof(DemoFilePrefix_t) == 16);

/// Abstract stream interface matching IDemoBuffer vtable (engine2.dll @ 0x1801ff800 / 0x1801ff920).
class IDemoBuffer {
public:
    virtual ~IDemoBuffer() = default;
    virtual bool Open(const char* path, bool read_only) = 0;         // +0x08
    virtual bool IsOpen() const = 0;                                  // +0x10
    virtual bool IsValid() const = 0;                                 // +0x18
    virtual void Seek(std::int32_t mode, std::int32_t offset) = 0;    // +0x28
    virtual std::int32_t Tell() const = 0;                            // +0x38
    virtual std::int32_t Size() const = 0;                            // +0x40
    virtual bool Read(void* dst, std::int32_t bytes) = 0;             // +0x50
    virtual std::uint32_t ReadVarInt32() = 0;                         // +0x60
};

/// In-memory demo buffer implementation of IDemoBuffer.
class CMemoryDemoBuffer final : public IDemoBuffer {
public:
    explicit CMemoryDemoBuffer(std::vector<std::uint8_t> data = {}) noexcept;

    bool Open(const char* path, bool read_only) override;
    bool IsOpen() const override;
    bool IsValid() const override;
    void Seek(std::int32_t mode, std::int32_t offset) override;
    std::int32_t Tell() const override;
    std::int32_t Size() const override;
    bool Read(void* dst, std::int32_t bytes) override;
    std::uint32_t ReadVarInt32() override;

    void SetData(std::vector<std::uint8_t> data) noexcept;

private:
    std::vector<std::uint8_t> data_;
    std::int32_t pos_{0};
    bool open_{false};
    bool valid_{false};
};

using SnappyUncompressFn = std::function<bool(const std::uint8_t* src, std::size_t src_len, std::vector<std::uint8_t>& out)>;

struct DemoFrameHeader {
    EDemoCommands command{EDemoCommands::DEM_Error};
    std::int32_t tick{0};
    bool compressed{false};
};

/// Clean-room reconstruction of CDemoFile (engine2.dll @ 0x1801ff800..0x180200960).
class CDemoFile {
public:
    CDemoFile() = default;
    ~CDemoFile() = default;

    /// engine2.dll @ 0x180200960
    bool Open(const char* filename, bool read_only, IDemoBuffer* buffer);
    void Close() noexcept;

    /// engine2.dll @ 0x180200290
    bool ReadDemoHeader(DemoFilePrefix_t& out_prefix);

    /// engine2.dll @ 0x1801ff800
    EDemoCommands ReadMessageType(std::int32_t* out_tick, bool* out_compressed);

    /// engine2.dll @ 0x1801ff920
    bool ReadMessage(std::vector<std::uint8_t>* out_payload,
                     bool compressed,
                     std::int32_t* out_wire_size = nullptr,
                     std::int32_t* out_uncompressed_size = nullptr);

    void SetSnappyUncompress(SnappyUncompressFn fn) noexcept { snappy_uncompress_ = std::move(fn); }

    [[nodiscard]] bool IsOpen() const noexcept { return is_open_ && demo_buffer_ != nullptr && demo_buffer_->IsOpen(); }
    [[nodiscard]] const std::string& GetFileName() const noexcept { return file_name_; }
    [[nodiscard]] std::int32_t GetProtocolVersion() const noexcept { return protocol_version_; }
    [[nodiscard]] std::int32_t GetFirstMessageOffset() const noexcept { return first_msg_offset_; }

private:
    std::string file_name_;                  // +0x08
    std::int32_t protocol_version_{0};       // +0x10
    bool read_only_{true};                   // +0x24
    bool is_open_{false};                    // +0x25
    IDemoBuffer* demo_buffer_{nullptr};      // +0x28
    std::vector<std::uint8_t> read_buf_;     // +0x190
    std::vector<std::uint8_t> decompress_buf_; // +0x1a0
    std::int32_t first_msg_offset_{0};       // +0x1b4
    SnappyUncompressFn snappy_uncompress_;
};

/// 8-byte full-packet index entry (CDemoPlayer + 0x18b8, engine2.dll @ 0x180029500).
struct FullPacketIndexEntry_t {
    std::int32_t tick{0};
    std::int32_t file_offset{0};
};

/// 24-byte queued demo command (CDemoPlayer + 0x1f0, engine2.dll @ 0x18002d540).
struct DemoCommandQueueEntry_t {
    EDemoCommands command{EDemoCommands::DEM_Error};
    std::int32_t tick{0};
    std::vector<std::uint8_t> payload;
};

/// Clean-room reconstruction of CDemoPlayer (engine2.dll @ 0x180029500..0x180033c00).
class CDemoPlayer {
public:
    CDemoPlayer() = default;
    ~CDemoPlayer() = default;

    /// engine2.dll @ 0x180033c00 / 0x180033660
    bool StartPlayback(const char* filename, IDemoBuffer* buffer, bool time_demo = false);

    /// engine2.dll @ 0x180029500
    void SkipToTick(std::int32_t tick, bool relative, bool pause);

    /// engine2.dll @ 0x18002d540
    bool ReadNextDemoCommand();

    /// engine2.dll @ 0x18002bc80
    bool InternalReadPacket(std::int32_t host_tick);

    void RegisterFullPacket(std::int32_t tick, std::int32_t file_offset);

    [[nodiscard]] bool IsPlaying() const noexcept { return playing_; }
    [[nodiscard]] bool IsPaused() const noexcept { return paused_; }
    [[nodiscard]] std::int32_t GetPlaybackTick() const noexcept { return playback_tick_; }
    [[nodiscard]] std::int32_t GetSkipToTick() const noexcept { return skip_to_tick_; }
    [[nodiscard]] std::int32_t GetFullPacketGoto() const noexcept { return full_packet_goto_; }
    [[nodiscard]] const DemoFilePrefix_t& GetFilePrefix() const noexcept { return file_prefix_; }
    [[nodiscard]] CDemoFile& GetDemoFile() noexcept { return demo_file_; }

private:
    std::int32_t playback_type_{0};                 // +0x10
    CDemoFile demo_file_;                           // +0x20
    DemoFilePrefix_t file_prefix_{};
    std::vector<DemoCommandQueueEntry_t> cmd_queue_; // +0x1e8
    std::int32_t start_tick_{0};                    // +0x200
    std::int32_t tick_delta_{0};                    // +0x204
    std::uint32_t skip_to_tick_{0xffffffffu};       // +0x208
    std::int32_t last_skip_tick_{0};                // +0x20c
    std::int32_t total_ticks_{0};                   // +0x12c
    std::int32_t playback_tick_{0};                 // +0x234
    bool playing_{false};                           // +0x1238
    bool stop_reading_{false};                      // +0x1239
    bool paused_{false};                            // +0x123a
    bool ignore_packets_{false};                    // +0x18a8
    bool got_first_packet_{false};                  // +0x18a9
    bool time_demo_{false};                         // +0x18aa
    bool end_of_demo_{false};                       // +0x18ae
    std::vector<FullPacketIndexEntry_t> full_packets_; // +0x18b8
    std::int32_t full_packet_goto_{-1};             // +0x18c8
};

/// Clean-room reconstruction of CDemoRecorder (engine2.dll @ 0x180028290 / 0x180028a90).
class CDemoRecorder {
public:
    static std::size_t EncodeVarInt32(std::uint32_t value, std::uint8_t* dst) noexcept;
    static bool SerializeFrame(EDemoCommands cmd,
                               std::int32_t tick,
                               bool compressed,
                               const std::uint8_t* payload,
                               std::size_t payload_size,
                               std::vector<std::uint8_t>& out_bytes);
};

} // namespace cs2::engine2
