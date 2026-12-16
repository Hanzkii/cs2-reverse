#include "demo_player.hpp"

#include <algorithm>
#include <cstring>

namespace cs2::engine2 {

CMemoryDemoBuffer::CMemoryDemoBuffer(std::vector<std::uint8_t> data) noexcept
    : data_(std::move(data)) {}

bool CMemoryDemoBuffer::Open(const char* /*path*/, bool /*read_only*/) {
    pos_ = 0;
    open_ = !data_.empty();
    valid_ = open_;
    return open_;
}

bool CMemoryDemoBuffer::IsOpen() const {
    return open_;
}

bool CMemoryDemoBuffer::IsValid() const {
    return valid_;
}

void CMemoryDemoBuffer::Seek(std::int32_t mode, std::int32_t offset) {
    if (!open_) {
        valid_ = false;
        return;
    }
    const std::int32_t size = Size();
    std::int32_t next = pos_;
    if (mode == 1) {
        // Absolute seek (SEEK_SET) as used in CDemoFile::ReadDemoHeader (engine2.dll @ 0x180200290)
        next = offset;
    } else if (mode == 0) {
        // Relative seek (SEEK_CUR) as used in CDemoFile::ReadMessage (engine2.dll @ 0x1801ff920)
        next = pos_ + offset;
    }
    if (next < 0 || next > size) {
        valid_ = false;
        pos_ = std::clamp(next, 0, size);
        return;
    }
    pos_ = next;
    valid_ = true;
}

std::int32_t CMemoryDemoBuffer::Tell() const {
    return pos_;
}

std::int32_t CMemoryDemoBuffer::Size() const {
    return static_cast<std::int32_t>(data_.size());
}

bool CMemoryDemoBuffer::Read(void* dst, std::int32_t bytes) {
    if (!open_ || bytes < 0 || pos_ + bytes > Size()) {
        valid_ = false;
        return false;
    }
    if (bytes > 0 && dst != nullptr) {
        std::memcpy(dst, data_.data() + pos_, static_cast<std::size_t>(bytes));
    }
    pos_ += bytes;
    valid_ = true;
    return true;
}

std::uint32_t CMemoryDemoBuffer::ReadVarInt32() {
    std::uint32_t result = 0;
    std::uint32_t shift = 0;
    for (int i = 0; i < 5; ++i) {
        if (pos_ >= Size()) {
            valid_ = false;
            return 0;
        }
        const std::uint8_t byte = data_[static_cast<std::size_t>(pos_++)];
        result |= static_cast<std::uint32_t>(byte & 0x7fu) << shift;
        if ((byte & 0x80u) == 0) {
            valid_ = true;
            return result;
        }
        shift += 7;
    }
    valid_ = false;
    return result;
}

void CMemoryDemoBuffer::SetData(std::vector<std::uint8_t> data) noexcept {
    data_ = std::move(data);
    pos_ = 0;
    open_ = !data_.empty();
    valid_ = open_;
}

bool CDemoFile::Open(const char* filename, bool read_only, IDemoBuffer* buffer) {
    if (IsOpen()) {
        return false;
    }
    file_name_ = filename != nullptr ? filename : "";
    read_only_ = read_only;
    demo_buffer_ = buffer;
    if (demo_buffer_ == nullptr || !demo_buffer_->Open(file_name_.c_str(), read_only_)) {
        demo_buffer_ = nullptr;
        is_open_ = false;
        return false;
    }
    is_open_ = demo_buffer_->IsOpen();
    first_msg_offset_ = 0;
    return is_open_;
}

void CDemoFile::Close() noexcept {
    demo_buffer_ = nullptr;
    is_open_ = false;
    first_msg_offset_ = 0;
}

bool CDemoFile::ReadDemoHeader(DemoFilePrefix_t& out_prefix) {
    if (!IsOpen()) {
        return false;
    }
    demo_buffer_->Seek(1, 0);
    if (!demo_buffer_->Read(&out_prefix, sizeof(DemoFilePrefix_t)) || !demo_buffer_->IsValid()) {
        return false;
    }
    out_prefix.magic[7] = '\0';
    if (std::memcmp(out_prefix.magic, DEMO_FILE_STAMP.data(), DEMO_FILE_STAMP.size()) != 0) {
        return false;
    }
    protocol_version_ = DEMO_PROTOCOL_VERSION;
    first_msg_offset_ = demo_buffer_->Tell();

    std::int32_t tick = 0;
    bool compressed = false;
    const EDemoCommands first_cmd = ReadMessageType(&tick, &compressed);
    if (first_cmd == EDemoCommands::DEM_FileHeader) {
        ReadMessage(nullptr, compressed);
        first_msg_offset_ = demo_buffer_->Tell();
    }
    return true;
}

EDemoCommands CDemoFile::ReadMessageType(std::int32_t* out_tick, bool* out_compressed) {
    if (out_compressed != nullptr) {
        *out_compressed = false;
    }
    if (!IsOpen()) {
        return EDemoCommands::DEM_Error;
    }
    const std::uint32_t raw_cmd = demo_buffer_->ReadVarInt32();
    if (!demo_buffer_->IsValid()) {
        return EDemoCommands::DEM_Error;
    }
    if (out_compressed != nullptr) {
        *out_compressed = ((raw_cmd >> 6) & 1u) != 0;
    }
    const std::uint32_t tick = demo_buffer_->ReadVarInt32();
    if (!demo_buffer_->IsValid()) {
        return EDemoCommands::DEM_Error;
    }
    if (out_tick != nullptr) {
        *out_tick = static_cast<std::int32_t>(tick);
    }
    return static_cast<EDemoCommands>(raw_cmd & 0xffffffbfu);
}

bool CDemoFile::ReadMessage(std::vector<std::uint8_t>* out_payload,
                            bool compressed,
                            std::int32_t* out_wire_size,
                            std::int32_t* out_uncompressed_size) {
    if (!IsOpen()) {
        return false;
    }
    const std::int32_t wire_size = static_cast<std::int32_t>(demo_buffer_->ReadVarInt32());
    if (!demo_buffer_->IsValid() || wire_size < 0) {
        return false;
    }
    if (out_wire_size != nullptr) {
        *out_wire_size = wire_size;
    }
    if (out_uncompressed_size != nullptr) {
        *out_uncompressed_size = wire_size;
    }
    if (out_payload == nullptr) {
        demo_buffer_->Seek(0, wire_size);
        return demo_buffer_->IsValid();
    }

    const std::int32_t avail = demo_buffer_->Size() - demo_buffer_->Tell();
    if (avail < wire_size) {
        return false;
    }

    read_buf_.resize(static_cast<std::size_t>(wire_size));
    if (!demo_buffer_->Read(read_buf_.data(), wire_size) || !demo_buffer_->IsValid()) {
        return false;
    }

    if (!compressed) {
        *out_payload = read_buf_;
        return true;
    }

    if (!snappy_uncompress_) {
        return false;
    }
    decompress_buf_.clear();
    if (!snappy_uncompress_(read_buf_.data(), read_buf_.size(), decompress_buf_)) {
        return false;
    }
    if (decompress_buf_.size() >= DEMO_MAX_UNCOMPRESSED_SIZE) {
        return false;
    }
    if (out_uncompressed_size != nullptr) {
        *out_uncompressed_size = static_cast<std::int32_t>(decompress_buf_.size());
    }
    *out_payload = decompress_buf_;
    return true;
}

bool CDemoPlayer::StartPlayback(const char* filename, IDemoBuffer* buffer, bool time_demo) {
    cmd_queue_.clear();
    if (!demo_file_.Open(filename, true, buffer)) {
        return false;
    }
    if (!demo_file_.ReadDemoHeader(file_prefix_)) {
        demo_file_.Close();
        return false;
    }
    playing_ = true;
    stop_reading_ = false;
    paused_ = false;
    ignore_packets_ = false;
    got_first_packet_ = false;
    time_demo_ = time_demo;
    full_packet_goto_ = -1;
    playback_tick_ = 0;
    return true;
}

void CDemoPlayer::SkipToTick(std::int32_t tick, bool relative, bool /*pause*/) {
    std::uint32_t target = static_cast<std::uint32_t>(tick);
    if (relative) {
        target = static_cast<std::uint32_t>(tick + playback_tick_);
    }
    if (target == DEMO_SKIP_RANDOM_TICK) {
        target = total_ticks_ > 0 ? static_cast<std::uint32_t>(total_ticks_ / 2) : 0u;
    }
    if (static_cast<std::int32_t>(target) < 0 || static_cast<std::int32_t>(target) == playback_tick_) {
        return;
    }

    full_packet_goto_ = -1;
    if (!time_demo_ && !full_packets_.empty()) {
        full_packet_goto_ = 0;
        for (std::size_t i = 0; i < full_packets_.size(); ++i) {
            if (static_cast<std::int32_t>(target) < full_packets_[i].tick) {
                break;
            }
            full_packet_goto_ = static_cast<std::int32_t>(i);
        }
        if (full_packet_goto_ >= 0) {
            const std::int32_t fp_tick = full_packets_[static_cast<std::size_t>(full_packet_goto_)].tick;
            if (fp_tick < playback_tick_ && playback_tick_ < static_cast<std::int32_t>(target)) {
                full_packet_goto_ = -1;
            }
        }
    }

    if (full_packet_goto_ < 0 && static_cast<std::int32_t>(target) < playback_tick_) {
        if (static_cast<std::int32_t>(target) > 0) {
            target |= DEMO_SKIP_BACKWARD_FLAG;
        }
    }

    skip_to_tick_ = target;
    last_skip_tick_ = playback_tick_;
    if (full_packet_goto_ < 0) {
        cmd_queue_.clear();
    }
}

bool CDemoPlayer::ReadNextDemoCommand() {
    if (!demo_file_.IsOpen()) {
        return false;
    }
    std::int32_t tick = 0;
    bool compressed = false;
    const EDemoCommands cmd = demo_file_.ReadMessageType(&tick, &compressed);
    if (cmd == EDemoCommands::DEM_Error || cmd == EDemoCommands::DEM_Stop) {
        return false;
    }
    DemoCommandQueueEntry_t entry;
    entry.command = cmd;
    entry.tick = tick;
    if (!demo_file_.ReadMessage(&entry.payload, compressed)) {
        return false;
    }
    cmd_queue_.push_back(std::move(entry));
    return true;
}

bool CDemoPlayer::InternalReadPacket(std::int32_t host_tick) {
    if (!demo_file_.IsOpen()) {
        playing_ = false;
        paused_ = false;
        return false;
    }
    if (ignore_packets_) {
        return false;
    }
    if (cmd_queue_.empty() && !ReadNextDemoCommand()) {
        stop_reading_ = true;
        return false;
    }
    while (!cmd_queue_.empty()) {
        const DemoCommandQueueEntry_t entry = std::move(cmd_queue_.front());
        cmd_queue_.erase(cmd_queue_.begin());
        playback_tick_ = entry.tick;
        if (entry.command == EDemoCommands::DEM_SyncTick) {
            tick_delta_ = host_tick;
            if (skip_to_tick_ != 0xffffffffu && (skip_to_tick_ & DEMO_SKIP_BACKWARD_FLAG) == DEMO_SKIP_BACKWARD_FLAG) {
                skip_to_tick_ &= ~DEMO_SKIP_BACKWARD_FLAG;
            }
        } else if (entry.command == EDemoCommands::DEM_Packet || entry.command == EDemoCommands::DEM_SignonPacket) {
            if (entry.command == EDemoCommands::DEM_Packet) {
                got_first_packet_ = true;
            }
            return true;
        } else if (entry.command == EDemoCommands::DEM_Stop) {
            stop_reading_ = true;
            return false;
        }
    }
    return false;
}

void CDemoPlayer::RegisterFullPacket(std::int32_t tick, std::int32_t file_offset) {
    full_packets_.push_back(FullPacketIndexEntry_t{tick, file_offset});
}

std::size_t CDemoRecorder::EncodeVarInt32(std::uint32_t value, std::uint8_t* dst) noexcept {
    std::size_t n = 0;
    do {
        std::uint8_t b = static_cast<std::uint8_t>(value & 0x7fu);
        value >>= 7;
        if (value != 0) {
            b |= 0x80u;
        }
        dst[n++] = b;
    } while (value != 0);
    return n;
}

bool CDemoRecorder::SerializeFrame(EDemoCommands cmd,
                                   std::int32_t tick,
                                   bool compressed,
                                   const std::uint8_t* payload,
                                   std::size_t payload_size,
                                   std::vector<std::uint8_t>& out_bytes) {
    std::uint8_t header_buf[15]{};
    std::size_t pos = 0;
    const std::uint32_t wire_cmd = static_cast<std::uint32_t>(cmd) | (compressed ? static_cast<std::uint32_t>(EDemoCommands::DEM_IsCompressed) : 0u);
    pos += EncodeVarInt32(wire_cmd, header_buf + pos);
    pos += EncodeVarInt32(static_cast<std::uint32_t>(tick), header_buf + pos);
    pos += EncodeVarInt32(static_cast<std::uint32_t>(payload_size), header_buf + pos);

    out_bytes.insert(out_bytes.end(), header_buf, header_buf + pos);
    if (payload != nullptr && payload_size > 0) {
        out_bytes.insert(out_bytes.end(), payload, payload + payload_size);
    }
    return true;
}

} // namespace cs2::engine2
