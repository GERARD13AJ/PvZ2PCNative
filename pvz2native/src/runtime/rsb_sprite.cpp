/* SPDX-License-Identifier: MIT */
/* See runtime/rsb_sprite.h; the RSB layout is described in runtime/rsb_index.h. */
#include <pvz2native/runtime/rsb_sprite.h>

#include <algorithm>
#include <cctype>
#include <cstring>

#include <zlib.h>

namespace pvz2native {
namespace {

std::uint32_t rd32(const std::uint8_t *p) {
    return p[0] | (std::uint32_t)p[1] << 8 | (std::uint32_t)p[2] << 16 | (std::uint32_t)p[3] << 24;
}

bool same_name(const char *a, const char *b, std::size_t max) {
    for (std::size_t i = 0; i < max; ++i) {
        if (std::tolower((unsigned char)a[i]) != std::tolower((unsigned char)b[i])) return false;
        if (a[i] == '\0') return true;
    }
    return false;
}

/* One pixel of an ETC1 block (Khronos "ETC1 Compressed RGB8 Texture"). */
void etc1_pixel(const std::uint8_t *b, int x, int y, std::uint8_t *rgb) {
    static const int kModifier[8][2] = {{2, 8}, {5, 17}, {9, 29}, {13, 42}, {18, 60}, {24, 80}, {33, 106}, {47, 183}};
    const bool flip = (b[3] & 1) != 0, diff = (b[3] & 2) != 0;
    const bool second = (flip ? y : x) >= 2;
    const int table = second ? (b[3] >> 2) & 7 : b[3] >> 5;
    const std::uint32_t bits = (std::uint32_t)b[4] << 24 | (std::uint32_t)b[5] << 16 | (std::uint32_t)b[6] << 8 | b[7];
    const int k = x * 4 + y;
    int delta = kModifier[table][bits >> k & 1];
    if (bits >> (k + 16) & 1) delta = -delta;
    for (int c = 0; c < 3; ++c) {
        int v;
        if (diff) {
            v = b[c] >> 3;
            if (second) v += (b[c] & 7) - ((b[c] & 4) != 0 ? 8 : 0);
            v = (v << 3 | v >> 2) & 255;
        } else {
            v = (second ? b[c] & 15 : b[c] >> 4) * 17;
        }
        rgb[c] = (std::uint8_t)std::clamp(v + delta, 0, 255);
    }
}

}  // namespace

RsbReader::RsbReader(const std::string &obb_path) {
    file_ = std::fopen(obb_path.c_str(), "rb");
    std::uint8_t head[0x34];
    if (file_ == nullptr || std::fread(head, 1, sizeof(head), file_) != sizeof(head) || std::memcmp(head, "1bsr", 4) != 0) return;
    const std::uint32_t count = rd32(head + 0x28), begin = rd32(head + 0x2c);
    stride_ = rd32(head + 0x30);
    if (stride_ < 0x88 || stride_ > 0x1000 || count > 100000) return;
    info_.resize((std::size_t)count * stride_);
    if (std::fseek(file_, (long)begin, SEEK_SET) != 0 || std::fread(info_.data(), 1, info_.size(), file_) != info_.size()) info_.clear();
}

RsbReader::~RsbReader() {
    if (file_ != nullptr) std::fclose(file_);
}

bool RsbReader::bytes(const char *rsg, int part, std::uint32_t begin, std::uint32_t size, std::vector<std::uint8_t> *out) {
    out->clear();
    for (std::size_t rec = 0; rec + stride_ <= info_.size() && stride_ != 0; rec += stride_) {
        if (!same_name(reinterpret_cast<const char *>(&info_[rec]), rsg, 0x80)) continue;
        const std::uint32_t base = rd32(&info_[rec + 0x80]);
        std::uint8_t head[0x5c];
        if (std::fseek(file_, (long)base, SEEK_SET) != 0 || std::fread(head, 1, sizeof(head), file_) != sizeof(head)) return false;
        const std::uint8_t *p = head + (part == 0 ? 0x18 : 0x28); /* offset, packed size, unpacked size */
        std::uint32_t left = rd32(p + 4);
        const std::uint32_t unpacked = rd32(p + 8), end = begin + size;
        if (end < begin || end > unpacked || std::fseek(file_, (long)(base + rd32(p)), SEEK_SET) != 0) return false;

        /* Unpacked in pieces: one atlas is 64 MB and only a few rows are wanted. */
        std::vector<std::uint8_t> in(1 << 16), chunk(1 << 16);
        z_stream z{};
        if (inflateInit(&z) != Z_OK) return false;
        out->reserve(size);
        std::uint32_t at = 0;
        int status = Z_OK;
        while (at < end && status == Z_OK) {
            if (z.avail_in == 0) {
                const std::size_t got = std::fread(in.data(), 1, std::min<std::size_t>(in.size(), left), file_);
                if (got == 0) break;
                left -= (std::uint32_t)got;
                z.next_in = in.data();
                z.avail_in = (uInt)got;
            }
            z.next_out = chunk.data();
            z.avail_out = (uInt)chunk.size();
            status = inflate(&z, Z_NO_FLUSH);
            const std::uint32_t made = (std::uint32_t)(chunk.size() - z.avail_out);
            const std::uint32_t from = std::max(at, begin), to = std::min(at + made, end);
            if (from < to) out->insert(out->end(), chunk.begin() + (from - at), chunk.begin() + (to - at));
            at += made;
        }
        inflateEnd(&z);
        return out->size() == size;
    }
    return false;
}

bool RsbReader::sprite(const Sprite &ref, std::vector<std::uint8_t> *rgba) {
    const std::uint32_t w = (std::uint32_t)ref.atlas_w, h = (std::uint32_t)ref.atlas_h;
    std::vector<std::uint8_t> data;
    rgba->assign((std::size_t)ref.w * ref.h * 4, 0);
    bool ok;
    if (ref.format == Format::Rgba8888) {
        ok = bytes(ref.rsg, 1, ref.y * w * 4, ref.h * w * 4, &data);
        for (int y = 0; ok && y < ref.h; ++y) std::memcpy(&(*rgba)[(std::size_t)y * ref.w * 4], &data[((std::size_t)y * w + ref.x) * 4], (std::size_t)ref.w * 4);
    } else {
        ok = bytes(ref.rsg, 1, 0, w * h * 3 / 2, &data);
        for (int y = 0; ok && y < ref.h; ++y) {
            for (int x = 0; x < ref.w; ++x) {
                const std::uint32_t ax = ref.x + x, ay = ref.y + y;
                std::uint8_t *px = &(*rgba)[((std::size_t)y * ref.w + x) * 4];
                etc1_pixel(&data[((ay / 4) * (w / 4) + ax / 4) * 8], ax & 3, ay & 3, px);
                px[3] = data[w * h / 2 + ay * w + ax];
            }
        }
    }
    const std::uint32_t crc = ok ? (std::uint32_t)crc32(0, rgba->data(), (uInt)rgba->size()) : 0;
    if (ok && crc == ref.crc) return true;
    std::printf("pvz2: [rsb-sprite] %s %d,%d %dx%d: %s (crc 0x%08x, expected 0x%08x)\n", ref.rsg, ref.x, ref.y, ref.w, ref.h,
                ok ? "different image" : "not readable", crc, ref.crc);
    rgba->clear();
    return false;
}

}  // namespace pvz2native
