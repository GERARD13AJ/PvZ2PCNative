/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_RSB_SPRITE_H
#define PVZ2NATIVE_RUNTIME_RSB_SPRITE_H

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace pvz2native {

/* Reads single images (and raw byte ranges) out of the user's own .obb, for
 * host-drawn widgets that must look like the game's. Nothing is written to disk
 * and nothing of the game ships with this program. */
class RsbReader {
public:
    enum class Format { Etc1A8, Rgba8888 }; /* ETC1 blocks then one alpha byte per pixel; plain RGBA */

    struct Sprite {
        const char *rsg;       /* package that holds the atlas */
        Format format;
        int atlas_w, atlas_h;
        int x, y, w, h;        /* rectangle in the atlas */
        std::uint32_t crc;     /* CRC-32 of the decoded RGBA pixels */
    };

    explicit RsbReader(const std::string &obb_path);
    ~RsbReader();
    RsbReader(const RsbReader &) = delete;
    RsbReader &operator=(const RsbReader &) = delete;

    /* RGBA, not premultiplied. False (with a log line) when the package differs. */
    bool sprite(const Sprite &ref, std::vector<std::uint8_t> *rgba);

    /* Bytes [begin, begin + size) of a package's unpacked data (part 0: files,
     * part 1: textures). */
    bool bytes(const char *rsg, int part, std::uint32_t begin, std::uint32_t size, std::vector<std::uint8_t> *out);

private:
    std::FILE *file_ = nullptr;
    std::vector<std::uint8_t> info_; /* RSG info table */
    std::uint32_t stride_ = 0;
};

}  // namespace pvz2native

#endif /* PVZ2NATIVE_RUNTIME_RSB_SPRITE_H */
