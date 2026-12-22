// SPDX-License-Identifier: MIT
#include <pvz2native/runtime/guest_zlib.h>
#include <pvz2native/runtime/guest_heap.h>
#include <pvz2native/runtime/store_catalog.h>

#include <algorithm>
#include <cstring>
#include <string>

#include <zlib.h>

namespace pvz2native {

namespace {

constexpr const char kMarketNeedle[] = "MarketScheduleEntries";
constexpr std::size_t kMarketNeedleLen = sizeof(kMarketNeedle) - 1;

/* Watches the bytes written by one inflate() call for the MARKET_SCHEDULE
 * marker. Large RSG groups are inflated through small output windows that the
 * engine copies elsewhere, so a memory scan is only worth scheduling for the
 * stream that actually carried the marker. */
struct OutputWatcher {
    bool suspect = false;
    std::string tail;

    void note(const std::uint8_t *data, std::size_t len) {
        if (suspect || len == 0) return;
        const std::uint8_t *needle_begin = reinterpret_cast<const std::uint8_t *>(kMarketNeedle);
        if (!tail.empty()) {
            std::string cross = tail;
            const std::size_t probe = std::min(len, kMarketNeedleLen - 1);
            cross.append(reinterpret_cast<const char *>(data), probe);
            if (cross.find(kMarketNeedle) != std::string::npos) {
                suspect = true;
                return;
            }
        }
        auto hit = std::search(data, data + len, needle_begin, needle_begin + kMarketNeedleLen);
        if (hit != data + len) {
            suspect = true;
            return;
        }
        if (len >= kMarketNeedleLen - 1) {
            tail.assign(reinterpret_cast<const char *>(data + len - (kMarketNeedleLen - 1)),
                        kMarketNeedleLen - 1);
        } else {
            tail.append(reinterpret_cast<const char *>(data), len);
            if (tail.size() > kMarketNeedleLen - 1) {
                tail.erase(0, tail.size() - (kMarketNeedleLen - 1));
            }
        }
    }

    void clear() {
        suspect = false;
        tail.clear();
    }
};

}  // namespace

struct GuestZlib::Stream {
    z_stream z{};
    bool open = false;
    bool pending_memory_scan = false;
    bool first_output_seen = false;
    uint32_t first_output_addr = 0;
    OutputWatcher market_watch;
};

namespace {

/* Guest z_stream field offsets (32-bit layout). */
constexpr uint32_t kNextIn = 0;
constexpr uint32_t kAvailIn = 4;
constexpr uint32_t kTotalIn = 8;
constexpr uint32_t kNextOut = 12;
constexpr uint32_t kAvailOut = 16;
constexpr uint32_t kTotalOut = 20;
constexpr uint32_t kMsg = 24;
constexpr uint32_t kState = 28;
constexpr uint32_t kDataType = 44;
constexpr uint32_t kAdler = 48;
constexpr uint32_t kStreamSize = 56;

uint32_t rd(const uint8_t *mem, uint32_t addr) {
    uint32_t v;
    std::memcpy(&v, mem + addr, 4);
    return v;
}

void wr(uint8_t *mem, uint32_t addr, uint32_t v) {
    std::memcpy(mem + addr, &v, 4);
}

bool window_ok(uint32_t mem_size, uint32_t addr, uint32_t len) {
    /* A zero-length window is legal and its pointer is never dereferenced. */
    if (len == 0) return true;
    return addr < mem_size && (uint64_t)addr + len <= mem_size;
}

/* Copies the guest's cursors into the host stream. Returns false if either
 * window falls outside guest memory. */
bool load_windows(z_stream &z, uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    const uint32_t in_addr = rd(mem, strm + kNextIn);
    const uint32_t in_len = rd(mem, strm + kAvailIn);
    const uint32_t out_addr = rd(mem, strm + kNextOut);
    const uint32_t out_len = rd(mem, strm + kAvailOut);
    if (!window_ok(mem_size, in_addr, in_len) || !window_ok(mem_size, out_addr, out_len)) return false;
    z.next_in = mem + in_addr;
    z.avail_in = in_len;
    z.next_out = mem + out_addr;
    z.avail_out = out_len;
    return true;
}

/* Writes the host stream's advanced cursors and counters back to the guest. */
void store_windows(const z_stream &z, uint8_t *mem, uint32_t strm) {
    wr(mem, strm + kNextIn, (uint32_t)(z.next_in - mem));
    wr(mem, strm + kAvailIn, z.avail_in);
    wr(mem, strm + kTotalIn, (uint32_t)z.total_in);
    wr(mem, strm + kNextOut, (uint32_t)(z.next_out - mem));
    wr(mem, strm + kAvailOut, z.avail_out);
    wr(mem, strm + kTotalOut, (uint32_t)z.total_out);
    wr(mem, strm + kDataType, (uint32_t)z.data_type);
    wr(mem, strm + kAdler, (uint32_t)z.adler);
    /* The guest may read msg on error and print it; it holds a HOST pointer
     * that means nothing in guest space, so never publish it. */
    wr(mem, strm + kMsg, 0);
}

}  // namespace

GuestZlib::GuestZlib() = default;

GuestZlib::~GuestZlib() {
    for (auto &kv : inflaters_) {
        if (kv.second->open) inflateEnd(&kv.second->z);
    }
    for (auto &kv : deflaters_) {
        if (kv.second->open) deflateEnd(&kv.second->z);
    }
}

/* Reading a page of guest memory that was never written makes Windows back it
 * with real memory: searching all 1.5 GB left the whole range resident. */
uint32_t GuestZlib::scan_size(uint32_t mem_size) const {
    return heap_ == nullptr ? mem_size : std::min(mem_size, heap_->high_water());
}

int GuestZlib::inflate_init(uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    if (!window_ok(mem_size, strm, kStreamSize)) return Z_STREAM_ERROR;
    std::lock_guard<std::mutex> lk(lock_);
    auto s = std::make_unique<Stream>();
    /* zalloc/zfree left null so the host zlib uses its own allocator: the
     * inflate state lives host-side and the guest never inspects it. */
    int rc = inflateInit(&s->z);
    if (rc != Z_OK) return rc;
    s->open = true;
    /* The guest tests `state != NULL` to tell an initialised stream from a
     * fresh one, so publish a non-null marker it will never dereference. */
    wr(mem, strm + kState, strm);
    wr(mem, strm + kMsg, 0);
    wr(mem, strm + kTotalIn, 0);
    wr(mem, strm + kTotalOut, 0);
    inflaters_[strm] = std::move(s);
    return Z_OK;
}

int GuestZlib::inflate_run(uint8_t *mem, uint32_t mem_size, uint32_t strm, int flush) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = inflaters_.find(strm);
    if (it == inflaters_.end()) return Z_STREAM_ERROR;
    Stream &svc = *it->second;
    if (svc.pending_memory_scan) {
        svc.pending_memory_scan = false;
        svc.first_output_seen = false;
        svc.market_watch.clear();
        store_catalog::maybe_patch_market_schedule_in_memory(mem, scan_size(mem_size));
    }
    if (!load_windows(svc.z, mem, mem_size, strm)) return Z_STREAM_ERROR;
    const uint32_t out_addr_before = (uint32_t)(svc.z.next_out - mem);
    const uLong total_before = svc.z.total_out;
    const uInt avail_before = svc.z.avail_out;
    if (!svc.first_output_seen && svc.z.total_out == 0 && svc.z.next_out != nullptr &&
        svc.z.avail_out > 0) {
        svc.first_output_seen = true;
        svc.first_output_addr = out_addr_before;
    }
    int rc = inflate(&svc.z, flush);
    const uLong written = svc.z.total_out - total_before;
    if (written > 0 && written <= avail_before) {
        svc.market_watch.note(mem + out_addr_before, static_cast<std::size_t>(written));
    }
    if (rc == Z_STREAM_END && svc.z.total_out >= 2u * 1024u * 1024u) {
        /* One z_stream normally inflates one RSG payload into a contiguous
         * output buffer. The engine also inflates very large groups through
         * small output windows that it copies elsewhere; in that case the
         * final cursor minus total_out is not the buffer base. Only use the
         * shortcut when the first output window and final cursor prove the
         * whole payload stayed contiguous. Otherwise scan guest memory on the
         * next zlib call (after the engine has copied the last chunk), and
         * only when this stream carried the MARKET_SCHEDULE marker. */
        const std::size_t produced = static_cast<std::size_t>(svc.z.total_out);
        const uint32_t next_out_addr = (uint32_t)(svc.z.next_out - mem);
        const bool contiguous = svc.first_output_seen && produced <= mem_size &&
                                svc.first_output_addr <= mem_size &&
                                produced <= (std::size_t)(mem_size - svc.first_output_addr) &&
                                next_out_addr == svc.first_output_addr + produced;
        if (contiguous) {
            store_catalog::maybe_patch_market_schedule(mem + svc.first_output_addr, produced);
        } else if (svc.market_watch.suspect) {
            /* The engine copies each inflated chunk into its group buffer and
             * may parse the group as soon as inflate returns Z_STREAM_END, so
             * try to patch guest memory right now. The RTON lives well before
             * the last chunk; if this copy cannot be patched yet, retry on the
             * next zlib call after the engine has copied the final chunk. */
            if (!store_catalog::maybe_patch_market_schedule_in_memory(mem, scan_size(mem_size))) {
                svc.pending_memory_scan = true;
            }
        }
    }
    store_windows(it->second->z, mem, strm);
    return rc;
}

int GuestZlib::inflate_reset(uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = inflaters_.find(strm);
    if (it == inflaters_.end()) return Z_STREAM_ERROR;
    if (it->second->pending_memory_scan) {
        it->second->pending_memory_scan = false;
        store_catalog::maybe_patch_market_schedule_in_memory(mem, scan_size(mem_size));
    }
    int rc = inflateReset(&it->second->z);
    it->second->first_output_seen = false;
    it->second->first_output_addr = 0;
    it->second->market_watch.clear();
    if (window_ok(mem_size, strm, kStreamSize)) {
        wr(mem, strm + kTotalIn, 0);
        wr(mem, strm + kTotalOut, 0);
        wr(mem, strm + kMsg, 0);
    }
    return rc;
}

int GuestZlib::inflate_end(uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = inflaters_.find(strm);
    if (it == inflaters_.end()) return Z_STREAM_ERROR;
    if (it->second->pending_memory_scan) {
        it->second->pending_memory_scan = false;
        store_catalog::maybe_patch_market_schedule_in_memory(mem, scan_size(mem_size));
    }
    int rc = inflateEnd(&it->second->z);
    it->second->open = false;
    inflaters_.erase(it);
    if (window_ok(mem_size, strm, kStreamSize)) wr(mem, strm + kState, 0);
    return rc;
}

int GuestZlib::deflate_init(uint8_t *mem, uint32_t mem_size, uint32_t strm, int level) {
    if (!window_ok(mem_size, strm, kStreamSize)) return Z_STREAM_ERROR;
    std::lock_guard<std::mutex> lk(lock_);
    auto s = std::make_unique<Stream>();
    int rc = deflateInit(&s->z, level);
    if (rc != Z_OK) return rc;
    s->open = true;
    wr(mem, strm + kState, strm);
    wr(mem, strm + kMsg, 0);
    wr(mem, strm + kTotalIn, 0);
    wr(mem, strm + kTotalOut, 0);
    deflaters_[strm] = std::move(s);
    return Z_OK;
}

int GuestZlib::deflate_run(uint8_t *mem, uint32_t mem_size, uint32_t strm, int flush) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = deflaters_.find(strm);
    if (it == deflaters_.end()) return Z_STREAM_ERROR;
    if (!load_windows(it->second->z, mem, mem_size, strm)) return Z_STREAM_ERROR;
    int rc = deflate(&it->second->z, flush);
    store_windows(it->second->z, mem, strm);
    return rc;
}

int GuestZlib::deflate_reset(uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = deflaters_.find(strm);
    if (it == deflaters_.end()) return Z_STREAM_ERROR;
    int rc = deflateReset(&it->second->z);
    if (window_ok(mem_size, strm, kStreamSize)) {
        wr(mem, strm + kTotalIn, 0);
        wr(mem, strm + kTotalOut, 0);
        wr(mem, strm + kMsg, 0);
    }
    return rc;
}

int GuestZlib::deflate_end(uint8_t *mem, uint32_t mem_size, uint32_t strm) {
    std::lock_guard<std::mutex> lk(lock_);
    auto it = deflaters_.find(strm);
    if (it == deflaters_.end()) return Z_STREAM_ERROR;
    int rc = deflateEnd(&it->second->z);
    it->second->open = false;
    deflaters_.erase(it);
    if (window_ok(mem_size, strm, kStreamSize)) wr(mem, strm + kState, 0);
    return rc;
}

}  // namespace pvz2native
