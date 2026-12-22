// SPDX-License-Identifier: MIT
/* Keysplosion 5.3.1 World Keys (host-side), built on the game's OWN systems.
 *
 * M0.8.47 rewrite. What the 13.5.2 game itself already does, verified in its
 * data and in a real save (see TEST_REPORT T-M0.8.47a):
 *
 *   - WORLDMAPLIST.RTON: every world after Egypt is "UnlockedFrom" a game
 *     feature, "<world>_stargate_start". It is exactly the feature the game
 *     grants when a world's key is won: egypt25's LevelDefinition has
 *     FirstRewardType "worldtrophy", FirstRewardParam "worldkey_pirate" and
 *     GameFeaturesToUnlock ["pirate_stargate_start", ...].
 *   - The player's unlocked features are saved in pp.dat (PlayerInfo) as the
 *     integer list "gf"; each integer is the index of the feature's name in
 *     the 135-entry name table of libPVZ2.so (.data.rel.ro VA 0x0296443C in
 *     13.5.2, found with tools/diagnostics/feature_table.py). In that table
 *     pirate..modern_stargate_start are 105..114 and played_gargantuar_egypt
 *     is 38.
 *   - pp.dat "wmed" lists the COMPLETED world-map events per world. Egypt is
 *     world 2. (local_profiles' PlayCount counts attempts, not wins.)
 *   - WHICH level: in 5.3.1 the Keysplosion came after "Ancient Egypt - Day 8",
 *     the Egypt Gargantuar battle. The 8.9.1 re-ordering moved that battle:
 *     in 13.5.2 the map shows it as Day 6 -- level file egypt6, map event 6,
 *     m_levelNodeType "miniboss", FirstIntroNarrative EGYPT_INTRO_GARGANTUAR,
 *     zombie egypt_gargantuar -- while egypt8 is now an ordinary level. The
 *     trigger follows the Gargantuar (the user's own memory, and the point of
 *     the Keysplosion), i.e. "wmed[w=2] contains 6" in 13.5.2.
 *
 * So Keysplosion is: on the first completed Egypt Gargantuar level the save's owner receives
 * 10 keys (state file); spending a key on a world adds that world's
 * "<world>_stargate_start" id to pp.dat's gf -- the same thing the game does
 * when it awards a world key -- before the game reads the save. Nothing in
 * the game's code is patched. While the game runs, a key is used
 * on the world carousel (carousel_tick) and the world is granted at once through
 * the game's own unlock functions. The feature ids are 13.5.2-specific; on any
 * other game version the module says so and does nothing.
 *
 * Gated by [mods] keysplosion = 1 (default off = original game). Turning it
 * off never removes anything: worlds already opened stay in the game's save.
 * Per-save state: <userdata>/worldkeys_state.json (format version 2). */

#include <pvz2native/runtime/worldkeys.h>

#include <pvz2native/config.h>
#include <pvz2native/dependencies/dependency.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/game/symbols.h>

#include "runtime_internal.h"

#include <algorithm>
#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

/* World names as the game uses them (and as the state file stores them). */
const char *const kWorlds[] = {
    "egypt", "pirate", "cowboy", "iceage", "lostcity", "future",
    "dark",  "beach",  "eighties", "dino", "modern",
};
constexpr int kWorldCount = 11;
constexpr int kFirstWorld = 0; /* egypt: always open */

/* 13.5.2 ROW: index of "<world>_stargate_start" in the game's feature-name
 * table (libPVZ2.so SHA-256 D7602782...280AF), by kWorlds index. Egypt has
 * no stargate feature (it is open from the start). */
constexpr const char *kSupportedVersion = "13.5.2-row-arm32";
constexpr int kStargateFeatureId[kWorldCount] = {
    -1,  /* egypt */
    105, /* pirate_stargate_start */
    106, /* cowboy_stargate_start */
    107, /* iceage_stargate_start */
    108, /* lostcity_stargate_start */
    109, /* future_stargate_start */
    110, /* dark_stargate_start */
    113, /* beach_stargate_start */
    111, /* eighties_stargate_start */
    112, /* dino_stargate_start */
    114, /* modern_stargate_start */
};
constexpr int kPlayedGargantuarEgyptId = 38; /* informational only */
constexpr int kEgyptWorldId = 2;
constexpr int kGargantuarEventId = 6; /* 13.5.2: egypt6, the Gargantuar miniboss (see above) */

constexpr const char *kKeysplosionLevel = "egypt6";
constexpr int kKeysplosionKeys = 10;
constexpr const char *kStateName = "worldkeys_state.json";

struct State {
    bool claimed = false;
    int keys = 0;
    bool opened[kWorldCount] = {};
};

int world_index(const char *id) {
    if (id == nullptr) return -1;
    for (int i = 0; i < kWorldCount; ++i) {
        if (std::strcmp(id, kWorlds[i]) == 0) return i;
    }
    return -1;
}

bool is_unlocked(const State &s, int idx) {
    return idx == kFirstWorld || (idx >= 0 && idx < kWorldCount && s.opened[idx]);
}

std::string state_path(const std::string &dir) { return dir + "/" + kStateName; }

/* Small hand-written parser/writer for the state file (fixed schema). */
bool load_state(const std::string &dir, State *out) {
    *out = State{};
    std::ifstream in(state_path(dir), std::ios::binary);
    if (!in) return true; /* no file yet: fresh state */
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    pvz2_event_log_printf("SAVE", "read_state", "path=\"%s\" bytes=%zu result=OK",
                          state_path(dir).c_str(), text.size());
    const std::size_t ver = text.find("\"version\"");
    if (ver == std::string::npos || text.find('2', ver) == std::string::npos) {
        std::printf("pvz2: [worldkeys] unsupported state file %s\n", state_path(dir).c_str());
        return false;
    }
    /* Tolerant of any JSON spacing: the launcher writes this file too. */
    auto value_after = [&](const char *key) -> std::string {
        const std::size_t at = text.find(std::string("\"") + key + "\"");
        if (at == std::string::npos) return std::string();
        std::size_t p = text.find(':', at);
        if (p == std::string::npos) return std::string();
        ++p;
        while (p < text.size() && (text[p] == ' ' || text[p] == '\t' || text[p] == '\r' || text[p] == '\n')) ++p;
        std::size_t e = p;
        while (e < text.size() && text[e] != ',' && text[e] != '}' && text[e] != '\n' && text[e] != '\r') ++e;
        return text.substr(p, e - p);
    };
    out->claimed = value_after("keysplosion_claimed").rfind("true", 0) == 0;
    const std::string keys = value_after("keys");
    if (!keys.empty()) {
        out->keys = std::atoi(keys.c_str());
        if (out->keys < 0) out->keys = 0;
        if (out->keys > kKeysplosionKeys) out->keys = kKeysplosionKeys;
    }
    const std::size_t opened_at = text.find("\"opened_worlds\"");
    if (opened_at != std::string::npos) {
        const std::size_t start = text.find('[', opened_at);
        const std::size_t end = text.find(']', start == std::string::npos ? opened_at : start);
        if (start != std::string::npos && end != std::string::npos && end > start) {
            const std::string body = text.substr(start + 1, end - start - 1);
            for (int i = 0; i < kWorldCount; ++i) {
                if (body.find(std::string("\"") + kWorlds[i] + "\"") != std::string::npos) {
                    out->opened[i] = true;
                }
            }
        }
    }
    return true;
}

bool save_state(const std::string &dir, const State &s) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::string path = state_path(dir);
    const std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::printf("pvz2: [worldkeys] cannot write %s\n", tmp.c_str());
            return false;
        }
        std::string opened = "[";
        bool first = true;
        for (int i = 0; i < kWorldCount; ++i) {
            if (!s.opened[i]) continue;
            if (!first) opened += ", ";
            opened += std::string("\"") + kWorlds[i] + "\"";
            first = false;
        }
        opened += "]";
        out << "{\n"
            << "  \"version\": 2,\n"
            << "  \"keysplosion_claimed\": " << (s.claimed ? "true" : "false") << ",\n"
            << "  \"keys\": " << s.keys << ",\n"
            << "  \"opened_worlds\": " << opened << "\n"
            << "}\n";
        if (!out) return false;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp, path, ec);
    }
    int opened_count = 0;
    for (int i = 0; i < kWorldCount; ++i) opened_count += s.opened[i] ? 1 : 0;
    pvz2_event_log_printf("SAVE", "write_state",
                          "path=\"%s\" keys=%d claimed=%d opened=%d result=%s", path.c_str(),
                          s.keys, s.claimed ? 1 : 0, opened_count, ec ? "FAIL" : "OK");
    return !ec;
}

/* --- minimal read-only RTON decoder (same wire format as tools/rton_dump.py),
 * recording where each value starts and ends so a single field can be
 * rewritten in place. */

struct RtonNode {
    enum Kind { kScalar, kString, kArray, kObject, kOther } kind = kOther;
    long long int_value = 0;
    std::string str;
    std::vector<RtonNode> items;
    std::vector<std::pair<std::string, RtonNode>> fields;
    std::size_t begin = 0; /* first byte of the value (its type byte) */
    std::size_t end = 0;   /* one past its last byte */
};

class RtonReader {
  public:
    RtonReader(const std::uint8_t *data, std::size_t size) : data_(data), size_(size) {}

    bool header() {
        if (size_ < 8 || std::memcmp(data_, "RTON", 4) != 0) return false;
        pos_ = 8;
        return true;
    }

    RtonNode root() {
        /* The top-level object has no 0x85 wrapper: its keys start right
         * after the 8-byte header and it ends with the 0xFF key. */
        RtonNode node;
        node.kind = RtonNode::kObject;
        node.begin = pos_;
        object_into(&node);
        node.end = pos_;
        if (kind_ != Kind::kOk) return RtonNode{};
        return node;
    }

    bool ok() const { return kind_ == Kind::kOk; }

  private:
    enum class Kind { kOk, kFail };
    Kind kind_ = Kind::kOk;
    const std::uint8_t *data_;
    std::size_t size_;
    std::size_t pos_ = 0;
    std::vector<std::string> strings90_;
    std::vector<std::string> strings92_;

    bool take(std::size_t n) {
        if (pos_ + n > size_) {
            kind_ = Kind::kFail;
            return false;
        }
        pos_ += n;
        return true;
    }
    std::uint8_t u8() {
        if (pos_ >= size_) {
            kind_ = Kind::kFail;
            return 0;
        }
        return data_[pos_++];
    }
    unsigned long long varint() {
        unsigned long long v = 0;
        int shift = 0;
        while (kind_ == Kind::kOk) {
            std::uint8_t b = u8();
            v |= (unsigned long long)(b & 0x7F) << shift;
            if ((b & 0x80) == 0) return v;
            shift += 7;
            if (shift > 35) break;
        }
        kind_ = Kind::kFail;
        return 0;
    }
    long long zigzag() {
        unsigned long long n = varint();
        return (long long)((n >> 1) ^ (unsigned long long)-(long long)(n & 1));
    }
    std::string text() {
        unsigned long long len = varint();
        if (kind_ != Kind::kOk || pos_ + len > size_) {
            kind_ = Kind::kFail;
            return std::string();
        }
        std::string out((const char *)data_ + pos_, (std::size_t)len);
        pos_ += (std::size_t)len;
        return out;
    }
    void rtid() {
        std::uint8_t k = u8();
        if (k == 0) return;
        if (k == 1) { varint(); varint(); take(4); return; }
        if (k == 2) { varint(); text(); varint(); varint(); take(4); return; }
        if (k == 3) { varint(); text(); varint(); text(); return; }
        kind_ = Kind::kFail;
    }
    void binary() {
        u8();
        text();
        varint();
    }
    std::string key() {
        std::uint8_t k = u8();
        if (k == 0xFF) return std::string("\xFF", 1);
        if (k == 0x02) return "*";
        if (k == 0x81) return text();
        if (k == 0x90) {
            std::string s = text();
            strings90_.push_back(s);
            return s;
        }
        if (k == 0x82) { varint(); return text(); }
        if (k == 0x83) { rtid(); return std::string(); }
        if (k == 0x84) return "RTID(0)";
        if (k == 0x87) { binary(); return std::string(); }
        if (k == 0x91) {
            unsigned long long i = varint();
            return i < strings90_.size() ? strings90_[(std::size_t)i] : std::string();
        }
        if (k == 0x92) {
            varint();
            std::string s = text();
            strings92_.push_back(s);
            return s;
        }
        if (k == 0x93) {
            unsigned long long i = varint();
            return i < strings92_.size() ? strings92_[(std::size_t)i] : std::string();
        }
        kind_ = Kind::kFail;
        return std::string();
    }

    void object_into(RtonNode *node) {
        while (kind_ == Kind::kOk) {
            std::string name = key();
            if (name.size() == 1 && (unsigned char)name[0] == 0xFF) return;
            if (kind_ != Kind::kOk) return;
            RtonNode child = value();
            node->fields.emplace_back(std::move(name), std::move(child));
        }
    }

    RtonNode value() {
        RtonNode node;
        node.begin = pos_;
        value_into(&node);
        node.end = pos_;
        return node;
    }

    void value_into(RtonNode *nodep) {
        RtonNode &node = *nodep;
        std::uint8_t k = u8();
        if (kind_ != Kind::kOk) return;
        switch (k) {
            case 0x00: node.kind = RtonNode::kScalar; node.int_value = 0; return;
            case 0x01: node.kind = RtonNode::kScalar; node.int_value = 1; return;
            case 0x02: node.kind = RtonNode::kOther; return;
            /* Every integer width keeps its value: the inherited reader only
             * skipped 0x08/0x10/0x12, which read pp.dat's "w": 2 as 0 and
             * hid the Egypt victory (T-M0.8.47a). */
            case 0x08: node.kind = RtonNode::kScalar; node.int_value = (std::int8_t)u8(); return;
            case 0x09: case 0x0B: node.kind = RtonNode::kScalar; return;
            case 0x0A: node.kind = RtonNode::kScalar; node.int_value = u8(); return;
            case 0x10: {
                std::int16_t v = 0;
                if (pos_ + 2 <= size_) std::memcpy(&v, data_ + pos_, 2);
                take(2);
                node.kind = RtonNode::kScalar;
                node.int_value = v;
                return;
            }
            case 0x12: {
                std::uint16_t v = 0;
                if (pos_ + 2 <= size_) std::memcpy(&v, data_ + pos_, 2);
                take(2);
                node.kind = RtonNode::kScalar;
                node.int_value = v;
                return;
            }
            case 0x11: case 0x13: node.kind = RtonNode::kScalar; return;
            case 0x20: {
                std::uint32_t v = 0;
                if (pos_ + 4 <= size_) std::memcpy(&v, data_ + pos_, 4);
                take(4);
                node.kind = RtonNode::kScalar;
                node.int_value = (std::int32_t)v;
                return;
            }
            case 0x21: node.kind = RtonNode::kScalar; node.int_value = 0; return;
            case 0x22: take(4); node.kind = RtonNode::kScalar; return; /* float */
            case 0x26: {
                std::uint32_t v = 0;
                if (pos_ + 4 <= size_) std::memcpy(&v, data_ + pos_, 4);
                take(4);
                node.kind = RtonNode::kScalar;
                node.int_value = v;
                return;
            }
            case 0x23: case 0x27: node.kind = RtonNode::kScalar; return;
            case 0x24: case 0x28: node.kind = RtonNode::kScalar; node.int_value = (long long)varint(); return;
            case 0x25: node.kind = RtonNode::kScalar; node.int_value = zigzag(); return;
            case 0x40: case 0x46: {
                std::int64_t v = 0;
                if (pos_ + 8 <= size_) std::memcpy(&v, data_ + pos_, 8);
                take(8);
                node.kind = RtonNode::kScalar;
                node.int_value = v;
                return;
            }
            case 0x41: case 0x47: node.kind = RtonNode::kScalar; return;
            case 0x42: take(8); node.kind = RtonNode::kScalar; return;
            case 0x43: node.kind = RtonNode::kScalar; return;
            case 0x44: case 0x48: node.kind = RtonNode::kScalar; node.int_value = (long long)varint(); return;
            case 0x45: node.kind = RtonNode::kScalar; node.int_value = zigzag(); return;
            case 0x81: node.kind = RtonNode::kString; node.str = text(); return;
            case 0x90:
                node.kind = RtonNode::kString;
                node.str = text();
                strings90_.push_back(node.str);
                return;
            case 0x91: {
                unsigned long long i = varint();
                node.kind = RtonNode::kString;
                if (i < strings90_.size()) node.str = strings90_[(std::size_t)i];
                return;
            }
            case 0x92:
                varint();
                node.kind = RtonNode::kString;
                node.str = text();
                strings92_.push_back(node.str);
                return;
            case 0x93: {
                unsigned long long i = varint();
                node.kind = RtonNode::kString;
                if (i < strings92_.size()) node.str = strings92_[(std::size_t)i];
                return;
            }
            case 0x82: varint(); node.kind = RtonNode::kString; node.str = text(); return;
            case 0x83: node.kind = RtonNode::kOther; rtid(); return;
            case 0x84: node.kind = RtonNode::kOther; return; /* RTID(0), no bytes */
            case 0x87: node.kind = RtonNode::kOther; binary(); return;
            case 0xBC: node.kind = RtonNode::kScalar; node.int_value = u8() != 0; return;
            case 0x85:
                node.kind = RtonNode::kObject;
                object_into(&node);
                return;
            case 0x86: {
                node.kind = RtonNode::kArray;
                if (u8() != 0xFD) { kind_ = Kind::kFail; return; }
                unsigned long long n = varint();
                for (unsigned long long i = 0; i < n && kind_ == Kind::kOk; ++i) {
                    node.items.push_back(value());
                }
                if (u8() != 0xFE) kind_ = Kind::kFail;
                return;
            }
            default:
                kind_ = Kind::kFail;
                return;
        }
    }
};

const RtonNode *obj_field(const RtonNode &node, const char *name) {
    if (node.kind != RtonNode::kObject) return nullptr;
    for (const auto &f : node.fields) {
        if (f.first == name) return &f.second;
    }
    return nullptr;
}

bool read_file(const std::string &path, std::vector<std::uint8_t> *out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    out->assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

bool write_file_atomic(const std::string &path, const std::vector<std::uint8_t> &bytes) {
    const std::string tmp = path + ".tmp-worldkeys";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write((const char *)bytes.data(), (std::streamsize)bytes.size());
        if (!out) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        ec.clear();
        std::filesystem::rename(tmp, path, ec);
    }
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

void append_varint(std::vector<std::uint8_t> *out, unsigned long long v) {
    do {
        std::uint8_t b = (std::uint8_t)(v & 0x7F);
        v >>= 7;
        if (v != 0) b |= 0x80;
        out->push_back(b);
    } while (v != 0);
}

std::string backup_once(const std::string &path) {
    std::error_code ec;
    std::string base = path + ".bak-worldkeys";
    std::string candidate = base;
    for (int i = 1; i < 100 && std::filesystem::exists(candidate, ec); ++i) {
        candidate = base + "-" + std::to_string(i);
    }
    std::filesystem::copy_file(path, candidate, std::filesystem::copy_options::none, ec);
    return ec ? std::string() : candidate;
}

/* What the module needs from pp.dat. */
struct PlayerSave {
    bool parsed = false;
    bool gargantuar_won = false; /* Egypt Gargantuar level completed */
    bool played_gargantuar_egypt = false;
    std::vector<long long> features; /* gf */
    std::size_t gf_begin = 0, gf_end = 0;
};

bool has_feature(const PlayerSave &p, long long id) {
    for (long long f : p.features) {
        if (f == id) return true;
    }
    return false;
}

PlayerSave read_player_save(const std::vector<std::uint8_t> &bytes) {
    PlayerSave out;
    RtonReader reader(bytes.data(), bytes.size());
    if (!reader.header()) return out;
    RtonNode root = reader.root();
    if (!reader.ok() || root.kind != RtonNode::kObject) return out;
    const RtonNode *objects = obj_field(root, "objects");
    if (objects == nullptr || objects->items.empty()) return out;
    const RtonNode *objdata = obj_field(objects->items[0], "objdata");
    if (objdata == nullptr) return out;
    const RtonNode *gf = obj_field(*objdata, "gf");
    const RtonNode *wmed = obj_field(*objdata, "wmed");
    if (gf == nullptr || gf->kind != RtonNode::kArray) return out;
    for (const RtonNode &f : gf->items) {
        if (f.kind != RtonNode::kScalar) return out; /* not the shape we know */
        out.features.push_back(f.int_value);
    }
    out.gf_begin = gf->begin;
    out.gf_end = gf->end;
    if (wmed != nullptr && wmed->kind == RtonNode::kArray) {
        for (const RtonNode &world : wmed->items) {
            const RtonNode *w = obj_field(world, "w");
            const RtonNode *events = obj_field(world, "e");
            if (w == nullptr || w->int_value != kEgyptWorldId || events == nullptr) continue;
            for (const RtonNode &ev : events->items) {
                const RtonNode *i = obj_field(ev, "i");
                if (i != nullptr && i->int_value == kGargantuarEventId) out.gargantuar_won = true;
            }
        }
    }
    out.played_gargantuar_egypt = has_feature(out, kPlayedGargantuarEgyptId);
    out.parsed = true;
    return out;
}

/* Rebuilds pp.dat with `add` appended to the gf array (same element encoding
 * the game writes: 0x24 varint). Everything outside the array is copied byte
 * for byte. */
std::vector<std::uint8_t> splice_features(const std::vector<std::uint8_t> &in, const PlayerSave &p,
                                          const std::vector<int> &add) {
    /* gf = 0x86 0xFD <count varint> <elements> 0xFE */
    std::size_t at = p.gf_begin + 2;
    while (at < p.gf_end && (in[at] & 0x80) != 0) ++at;
    const std::size_t elems_begin = at + 1;
    const std::size_t elems_end = p.gf_end - 1;
    std::vector<std::uint8_t> out(in.begin(), in.begin() + (std::ptrdiff_t)p.gf_begin);
    out.push_back(0x86);
    out.push_back(0xFD);
    append_varint(&out, p.features.size() + add.size());
    out.insert(out.end(), in.begin() + (std::ptrdiff_t)elems_begin, in.begin() + (std::ptrdiff_t)elems_end);
    for (int id : add) {
        out.push_back(0x24);
        append_varint(&out, (unsigned long long)id);
    }
    out.push_back(0xFE);
    out.insert(out.end(), in.begin() + (std::ptrdiff_t)p.gf_end, in.end());
    return out;
}

/* Core flow, run before the game reads its save (and by the self-test). */
int process_profile(const std::string &userdata_dir) {
    State state;
    if (!load_state(userdata_dir, &state)) return 1;

    const std::string pp_path = userdata_dir + "/pp.dat";
    std::vector<std::uint8_t> pp;
    if (!read_file(pp_path, &pp)) {
        std::printf("pvz2: [worldkeys] no pp.dat in %s yet (new game): nothing to do until the Egypt Gargantuar (Day 6)\n",
                    userdata_dir.c_str());
        pvz2_event_log_printf("SAVE", "read_pp", "path=\"%s\" result=MISSING", pp_path.c_str());
        return 0;
    }
    PlayerSave save = read_player_save(pp);
    pvz2_event_log_printf("SAVE", "read_pp",
                          "path=\"%s\" bytes=%zu parsed=%d gargantuar_won=%d played_gargantuar_egypt=%d "
                          "features=%zu",
                          pp_path.c_str(), pp.size(), save.parsed ? 1 : 0,
                          save.gargantuar_won ? 1 : 0, save.played_gargantuar_egypt ? 1 : 0,
                          save.features.size());
    if (!save.parsed) {
        std::printf("pvz2: [worldkeys] ERROR: pp.dat has a shape this module does not understand; "
                    "save left untouched, World Keys inactive this session\n");
        return 1;
    }

    bool state_changed = false;
    if (save.gargantuar_won && !state.claimed) {
        state.claimed = true;
        state.keys += kKeysplosionKeys;
        state_changed = true;
        std::printf("pvz2: [worldkeys] Keysplosion! Egypt Gargantuar (Day 6) defeated: +%d World Keys\n",
                    kKeysplosionKeys);
        pvz2_event_log_printf("WORLDKEYS", "keysplosion", "egypt6 defeated: +%d keys (total=%d)",
                              kKeysplosionKeys, state.keys);
    }

    /* Worlds the game itself unlocked (its own key from a Zomboss victory)
     * count as open without spending one of ours. */
    for (int i = 1; i < kWorldCount; ++i) {
        if (!state.opened[i] && has_feature(save, kStargateFeatureId[i])) {
            state.opened[i] = true;
            state_changed = true;
            std::printf("pvz2: [worldkeys] '%s' already unlocked by the game itself\n", kWorlds[i]);
        }
    }

    /* Worlds opened with a key but not yet in the save: add their feature. */
    std::vector<int> add;
    std::string names;
    for (int i = 1; i < kWorldCount; ++i) {
        if (state.opened[i] && !has_feature(save, kStargateFeatureId[i])) {
            add.push_back(kStargateFeatureId[i]);
            names += std::string(names.empty() ? "" : ", ") + kWorlds[i];
        }
    }
    if (!add.empty()) {
        std::vector<std::uint8_t> patched = splice_features(pp, save, add);
        PlayerSave check = read_player_save(patched);
        bool all_present = check.parsed;
        for (int id : add) all_present = all_present && has_feature(check, id);
        if (!all_present || check.features.size() != save.features.size() + add.size()) {
            std::printf("pvz2: [worldkeys] ERROR: patched pp.dat did not re-read correctly; "
                        "save left untouched\n");
            return 1;
        }
        const std::string backup = backup_once(pp_path);
        if (backup.empty()) {
            std::printf("pvz2: [worldkeys] ERROR: could not back up pp.dat; save left untouched\n");
            return 1;
        }
        if (!write_file_atomic(pp_path, patched)) {
            std::printf("pvz2: [worldkeys] ERROR: cannot write pp.dat\n");
            pvz2_event_log_printf("SAVE", "write_pp",
                                  "path=\"%s\" added=%zu old_features=%zu new_features=%zu result=FAIL",
                                  pp_path.c_str(), add.size(), save.features.size(),
                                  check.features.size());
            return 1;
        }
        pvz2_event_log_printf("SAVE", "write_pp",
                              "path=\"%s\" added=%zu old_features=%zu new_features=%zu "
                              "added_worlds=\"%s\" backup=\"%s\" result=OK",
                              pp_path.c_str(), add.size(), save.features.size(),
                              check.features.size(), names.c_str(), backup.c_str());
        std::printf("pvz2: [worldkeys] opened in the game's save (pp.dat gf): %s; backup=%s\n",
                    names.c_str(), backup.c_str());
    }

    if (state_changed || state.claimed || state.keys != 0) {
        if (!save_state(userdata_dir, state)) return 1;
    }

    int unlocked = 0;
    for (int i = 0; i < kWorldCount; ++i) unlocked += is_unlocked(state, i) ? 1 : 0;
    std::printf("pvz2: [worldkeys] state: keys=%d claimed=%d unlocked=%d/11 (egypt + %d) "
                "gargantuar_won=%d played_gargantuar_egypt=%d\n",
                state.keys, state.claimed ? 1 : 0, unlocked, unlocked - 1, save.gargantuar_won ? 1 : 0,
                save.played_gargantuar_egypt ? 1 : 0);
    pvz2_event_log_printf("WORLDKEYS", "state",
                          "keys=%d claimed=%d unlocked=%d/11 gargantuar_won=%d played_gargantuar_egypt=%d",
                          state.keys, state.claimed ? 1 : 0, unlocked, save.gargantuar_won ? 1 : 0,
                          save.played_gargantuar_egypt ? 1 : 0);
    return 0;
}

/* --- module state for the in-game API ----------------------------------- */

bool g_session_active = false;
std::string g_userdata;
State g_state;

int api_grant_victory(const char *level_id, const std::string &dir, State *state) {
    if (level_id == nullptr || std::strcmp(level_id, kKeysplosionLevel) != 0) return 0;
    if (state->claimed) return 0;
    state->claimed = true;
    state->keys += kKeysplosionKeys;
    save_state(dir, *state);
    std::printf("pvz2: [worldkeys] Keysplosion! first Egypt Gargantuar victory: +%d World Keys\n",
                kKeysplosionKeys);
    return 1;
}

int api_open_world(const char *world_id, const std::string &dir, State *state) {
    const int idx = world_index(world_id);
    if (idx < 0) return -1;
    if (is_unlocked(*state, idx)) return 1;
    if (state->keys <= 0) return 0;
    State next = *state;
    next.keys -= 1;
    next.opened[idx] = true;
    /* A key that cannot be written down is not spent. */
    if (!save_state(dir, next)) return -1;
    *state = next;
    std::printf("pvz2: [worldkeys] opened world '%s' (keys left: %d)\n", world_id, state->keys);
    pvz2_event_log_printf("WORLDKEYS", "open_world", "world=%s keys_left=%d", world_id, state->keys);
    return 1;
}

/* --- opening a world while the game runs ---------------------------------
 *
 * PlayerInfo::UnlockGameFeature(this, id) is the function the game itself
 * calls to grant a feature (its reward code and its own debug grants use it).
 * It ignores a feature the player already has, appends the id to the vector
 * that is saved as pp.dat "gf", and tells the listeners. The current player
 * is virtual +0xc of the profile manager, exactly as at 0x1bbc454.
 *
 * It runs between frames. Every address is 13.5.2-specific and checked before
 * use; when any check fails nothing is called and the world opens at the next
 * start, from the state file, as before. */
constexpr std::uint32_t kUnlockFeatureVa = 0x1aa1b2c;
constexpr std::uint32_t kUnlockFeatureWords[] = {
    0xe92d48f0, 0xe28db010, 0xe24dd020, 0xe59f21f4, 0xe08f2002, 0xe5922000,
    0xe5922000, 0xe50b2014, 0xe1a02000, 0xe5b2314c, 0xe58d100c, 0xe5926004,
};
constexpr std::uint32_t kProfileMgrPtrVa = 0x29fd264;
constexpr std::uint32_t kFeaturesOffset = 0x14c;

std::vector<int> g_live_queue; /* kWorlds indexes waiting for the frame tick */
int g_live_result = 0;         /* pvz2_worldkeys_live_result() */

bool guest_read(std::uint32_t addr, void *out, std::uint32_t bytes) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || addr < 0x1000u || (std::uint64_t)addr + bytes > img->mem_size) return false;
    std::memcpy(out, static_cast<const std::uint8_t *>(img->mem) + addr, bytes);
    return true;
}

bool guest_u32(std::uint32_t addr, std::uint32_t *out) { return (addr & 3u) == 0 && guest_read(addr, out, 4); }

/* The live unlocked-features vector of a PlayerInfo. */
bool live_features(std::uint32_t player, std::vector<int> *out) {
    std::uint32_t begin = 0, end = 0;
    if (!guest_u32(player + kFeaturesOffset, &begin) || !guest_u32(player + kFeaturesOffset + 4, &end)) return false;
    if (begin == 0 || end < begin || ((end - begin) & 3u) != 0 || end - begin > 4096u) return false;
    out->resize((end - begin) / 4);
    return out->empty() || guest_read(begin, out->data(), end - begin);
}

bool contains(const std::vector<int> &v, int id) {
    for (int x : v) if (x == id) return true;
    return false;
}

/* Returns nullptr on success, or why the world was not opened live. */
const char *unlock_live(int idx) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || img->is_64bit) return "no 32-bit game image";
    const std::uint32_t so = static_cast<std::uint32_t>(img->so_base);
    std::uint32_t words[sizeof(kUnlockFeatureWords) / 4] = {};
    if (!guest_read(so + kUnlockFeatureVa, words, sizeof(words)) ||
        std::memcmp(words, kUnlockFeatureWords, sizeof(words)) != 0) {
        return "game function fingerprint differs";
    }
    std::uint32_t mgr = 0, vtable = 0, getter = 0;
    if (!guest_u32(so + kProfileMgrPtrVa, &mgr) || mgr == 0) return "no profile manager yet";
    if (!guest_u32(mgr, &vtable) || !guest_u32(vtable + 0xc, &getter) || getter < so ||
        getter >= so + img->so_span) {
        return "profile manager not recognised";
    }
    const std::uint32_t player = pvz2native::call_guest_between_frames(getter, mgr, 0);
    std::vector<int> live;
    if (player == 0 || !live_features(player, &live)) return "no player loaded";

    /* The object must be the player of this save: everything unlocked on disk
     * has to be there. */
    std::vector<std::uint8_t> pp;
    if (!read_file(g_userdata + "/pp.dat", &pp)) return "no pp.dat yet";
    const PlayerSave disk = read_player_save(pp);
    if (!disk.parsed || disk.features.empty()) return "pp.dat has no unlocked features";
    for (int id : disk.features) {
        if (!contains(live, id)) return "live player does not match pp.dat";
    }

    const int id = kStargateFeatureId[idx];
    if (contains(live, id)) return nullptr;
    pvz2native::call_guest_between_frames(so + kUnlockFeatureVa, player, (std::uint32_t)id);
    std::vector<int> after;
    if (!live_features(player, &after) || !contains(after, id) || after.size() < live.size() + 1) {
        return "the game did not register the feature";
    }
    return nullptr;
}

void run_live_queue() {
    std::vector<int> queue;
    queue.swap(g_live_queue);
    for (int idx : queue) {
        const char *why = unlock_live(idx);
        g_live_result = why == nullptr ? 1 : -1;
        if (why == nullptr) {
            std::printf("pvz2: [worldkeys] '%s' opened live by the game's own unlock (feature %d)\n",
                        kWorlds[idx], kStargateFeatureId[idx]);
        } else {
            std::printf("pvz2: [worldkeys] '%s' not opened live (%s); it opens on the next start\n",
                        kWorlds[idx], why);
        }
        std::fflush(stdout);
        pvz2_event_log_printf("WORLDKEYS", "open_live", "world=%s feature=%d result=%s reason=\"%s\"",
                              kWorlds[idx], kStargateFeatureId[idx], why == nullptr ? "OK" : "DEFERRED",
                              why == nullptr ? "" : why);
    }
}

/* Test hook, like PVZ2_TEST_TOUCH_FILE: a file holding one world id opens it
 * as the overlay's button would. */
void poll_test_open() {
    static const char *path = std::getenv("PVZ2_TEST_OPEN_WORLD_FILE");
    if (path == nullptr) return;
    std::string world;
    {
        std::ifstream f(path);
        if (!f || !(f >> world)) return;
    }
    std::remove(path);
    std::printf("pvz2: [worldkeys] test open '%s' -> %d\n", world.c_str(),
                pvz2_worldkeys_open_world(world.c_str()));
}

/* --- the world carousel (13.5.2) ------------------------------------------
 *
 * 8.8.1 spends World Keys on the map itself: a key counter in the top bar and
 * a "use key" button in a locked world's preview window (UseKeyButton in its
 * PACKAGES/HOTUI/WORLDPREVIEWDIALOG.RTON). 13.5.2 dropped those two widgets but
 * kept what they called: UniverseMap::UnlockWorlds(vector<string>), which
 * scrolls to the world, plays the padlock animation with the sound
 * "Play_UI_Map_Key_World_Unlock" and marks the world as open.
 *
 * Objects, each checked by its vtable before anything else is read:
 *   LawnApp (static pointer) +0x680 -> WorldMap +0x19c -> UniverseMap
 *   (the world carousel; null unless it is on screen) +0x17c -> the centred
 *   UniverseWorldButton, whose +0x130 is its row in WORLDMAPLIST and +0x12c
 *   its state bits (2 = open, 4 = coming soon). LawnApp +0x684 -> the open
 *   dialog, here AdaptorWorldPreviewScreen. */
constexpr std::uint32_t kLawnAppPtrVa = 0x2a34944;
constexpr std::uint32_t kWorldMapVtable = 0x28c4570;
constexpr std::uint32_t kUniverseMapVtable = 0x28c3c38;
constexpr std::uint32_t kWorldButtonVtable = 0x28d4498;
constexpr std::uint32_t kWorldPreviewVtable = 0x29129e8;
constexpr std::uint32_t kWorldListPtrVa = 0x2a351f0; /* what the getter at 0x1d31c60 returns */
constexpr std::uint32_t kTransitionVtable = 0x298128c; /* TransitionOverlayWidget, LawnApp +0x698 */
constexpr std::uint32_t kGameTimePtrVa = 0x29fd2cc;    /* -> clock object, seconds at +0x18 */
constexpr std::uint32_t kGuestOperatorNewVa = 0x2896d80;
constexpr std::uint32_t kUnlockWorldsVa = 0xa64038;
constexpr std::uint32_t kUnlockWorldsWords[] = {
    0xe92d4ff0, 0xe28db01c, 0xe24dd024, 0xe1a08000, 0xe59f020c, 0xe08f0000,
};
constexpr int kSettledTicks = 3;   /* frames the same view has to last */
constexpr int kBarTicks = 30;      /* frames a new map takes to show its top bar */
constexpr int kCloseTicks = 300;   /* frames the preview window gets to close */

struct Carousel {
    bool top_bar = false;      /* a map with the coin/gem bar is in front */
    bool preview = false;      /* the preview window of the centred world is open */
    std::uint32_t world_map = 0;
    std::uint32_t map = 0;     /* UniverseMap, 0 when it is not on screen */
    int row = -1;              /* centred world: its row in WORLDMAPLIST, -1 not read */
    std::uint32_t state = 0;   /* and its state bits */
    int locked_world = -1;     /* kWorlds index of the centred locked world */
    std::string feature;       /* its "<world>_stargate_start" */
};
Carousel g_carousel;
int g_settled = 0;
int g_map_ticks = 0; /* frames since this map was made */
int g_open_ticks = 0;      /* > 0: a key was used, waiting for the window to close */
int g_open_world = -1;

bool guest_write(std::uint32_t addr, const void *in, std::uint32_t bytes) {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || addr < 0x1000u || (std::uint64_t)addr + bytes > img->mem_size) return false;
    std::memcpy(static_cast<std::uint8_t *>(img->mem) + addr, in, bytes);
    return true;
}

/* libc++ std::string (32-bit): short form inline, long form {cap|1, size, ptr}. */
bool guest_string(std::uint32_t addr, std::string *out) {
    std::uint8_t raw[12];
    if (!guest_read(addr, raw, sizeof(raw))) return false;
    if ((raw[0] & 1u) == 0) {
        const unsigned n = raw[0] >> 1;
        if (n > 10) return false;
        out->assign(reinterpret_cast<const char *>(raw + 1), n);
        return true;
    }
    std::uint32_t size = 0, ptr = 0;
    std::memcpy(&size, raw + 4, 4);
    std::memcpy(&ptr, raw + 8, 4);
    if (size > 128) return false;
    out->resize(size);
    return guest_read(ptr, &(*out)[0], size);
}

/* How much of the screen the game's own fade covers now, 0 to 1: its overlay's
 * Draw (VA 0x1bc83d4) done again. +0xb8 running, +0x84 way (1 covers, 2
 * uncovers), +0x88 style (1 paints nothing over the map), +0xa0 length, +0xa4 start, +0xa8 elapsed when paused. */
float read_fade() {
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || img->is_64bit) return 0.0f;
    const std::uint32_t so = static_cast<std::uint32_t>(img->so_base);
    std::uint32_t app = 0, overlay = 0, vtable = 0, way = 0, style = 0, clock = 0;
    std::uint8_t running = 0;
    float t[3] = {0, 0, 0}, now = 0.0f;
    if (!guest_u32(so + kLawnAppPtrVa, &app) || app == 0 || !guest_u32(app + 0x698, &overlay) || overlay == 0 ||
        !guest_u32(overlay, &vtable) || vtable != so + kTransitionVtable || !guest_read(overlay + 0xb8, &running, 1) ||
        running != 1 || !guest_u32(overlay + 0x84, &way) || (way != 1 && way != 2) ||
        !guest_u32(overlay + 0x88, &style) || style == 1 ||
        !guest_read(overlay + 0xa0, t, sizeof(t)) || !(t[0] > 0.0f)) {
        return 0.0f;
    }
    float elapsed = t[2];
    if (elapsed == FLT_MAX) {
        if (!guest_u32(so + kGameTimePtrVa, &clock) || clock == 0 || !guest_read(clock + 0x18, &now, 4)) return 0.0f;
        elapsed = now - t[1];
    }
    float x = std::clamp(elapsed / t[0], 0.0f, 1.0f);
    for (int i = 0; i < 2; ++i) x = x * x * (3.0f - 2.0f * x);
    return way == 1 ? x : 1.0f - x;
}

Carousel read_carousel() {
    Carousel c;
    const pvz2_elf_image_t *img = pvz2native::runtime::g_image;
    if (img == nullptr || img->is_64bit) return c;
    const std::uint32_t so = static_cast<std::uint32_t>(img->so_base);
    const auto is_a = [&](std::uint32_t obj, std::uint32_t vtable) {
        std::uint32_t v = 0;
        return obj != 0 && guest_u32(obj, &v) && v == so + vtable;
    };
    std::uint32_t app = 0, world_map = 0, map = 0, dialog = 0, manager = 0, modal = 0;
    if (!guest_u32(so + kLawnAppPtrVa, &app) || app == 0 || !guest_u32(app + 0x680, &world_map) ||
        !is_a(world_map, kWorldMapVtable) || !guest_u32(world_map + 0x19c, &map)) {
        return c;
    }
    c.world_map = world_map;
    /* Not under a dialog (LawnApp's current one, the widget manager's modal
     * one), and only while the map is attached to the widget manager. */
    if (map != 0 && !is_a(map, kUniverseMapVtable)) return c;
    if (!guest_u32(app + 0x684, &dialog) || !guest_u32(map != 0 ? map + 0x18 : world_map + 0x10, &manager) ||
        manager == 0 || !guest_u32(manager + 0x8c, &modal)) {
        return c;
    }
    c.preview = map != 0 && is_a(dialog, kWorldPreviewVtable);
    c.top_bar = dialog == 0 && modal == 0;
    if (map == 0 || (!c.preview && !c.top_bar)) return c;
    c.map = map;
    std::uint32_t button = 0, row = 0, state = 0;
    if (!guest_u32(map + 0x17c, &button) || !is_a(button, kWorldButtonVtable) ||
        !guest_u32(button + 0x130, &row) || !guest_u32(button + 0x12c, &state) || row > 64) {
        return c;
    }
    /* Read again every time: a kept address goes stale if the game makes the
     * list again. */
    std::uint32_t list = 0, rows = 0;
    c.row = static_cast<int>(row);
    c.state = state;
    if (!guest_u32(so + kWorldListPtrVa, &list) || list == 0 || !guest_u32(list + 4, &rows) ||
        !guest_string(rows + row * 0x98u + 0xc, &c.feature)) {
        return c;
    }
    if ((state & 6u) != 0) return c; /* open, or coming soon */
    for (int i = 0; i < kWorldCount; ++i) {
        if (kStargateFeatureId[i] >= 0 && c.feature == std::string(kWorlds[i]) + "_stargate_start") c.locked_world = i;
    }
    return c;
}

/* Runs the game's own unlock of the centred world. */
const char *play_original_unlock(const Carousel &c) {
    const std::uint32_t so = static_cast<std::uint32_t>(pvz2native::runtime::g_image->so_base);
    std::uint32_t words[sizeof(kUnlockWorldsWords) / 4] = {};
    if (!guest_read(so + kUnlockWorldsVa, words, sizeof(words)) ||
        std::memcmp(words, kUnlockWorldsWords, sizeof(words)) != 0) {
        return "UnlockWorlds fingerprint differs";
    }
    /* One guest block, kept for the session: vector, its string, the text. */
    static std::uint32_t block = 0;
    if (block == 0) block = pvz2native::call_guest_between_frames(so + kGuestOperatorNewVa, 96, 0);
    if (block == 0) return "no guest memory";
    const std::uint32_t str = block + 16, text = block + 32;
    const std::uint32_t vec[3] = {str, str + 12, str + 12};
    const std::uint32_t rep[3] = {49u, (std::uint32_t)c.feature.size(), text};
    if (c.feature.size() > 47 || !guest_write(block, vec, sizeof(vec)) || !guest_write(str, rep, sizeof(rep)) ||
        !guest_write(text, c.feature.c_str(), (std::uint32_t)c.feature.size() + 1)) {
        return "guest memory not writable";
    }
    pvz2native::call_guest_between_frames(so + kUnlockWorldsVa, c.map, block);
    return nullptr;
}

/* One line per window opened: which world it is and why the key button is
 * there or not, so that a report can be read from the log alone. */
void log_preview(const Carousel &c) {
    const bool locked = c.locked_world >= 0;
    const char *why = !g_state.claimed                          ? "NO_KEYS_YET"
                      : locked && is_unlocked(g_state, c.locked_world) ? "ALREADY_OPENED_WITH_A_KEY"
                      : locked && g_state.keys <= 0              ? "NO_KEYS_LEFT"
                      : locked                                   ? "USE_KEY_SHOWN"
                      : c.row < 0                                ? "WORLD_NOT_READ"
                      : (c.state & 2u) != 0                      ? "WORLD_OPEN"
                      : (c.state & 4u) != 0                      ? "COMING_SOON"
                                                                 : "NOT_A_KEY_WORLD";
    std::printf("pvz2: [worldkeys] world window: row=%d state=0x%x feature='%s' keys=%d -> %s\n", c.row, c.state,
                c.feature.c_str(), g_state.keys, why);
    pvz2_event_log_printf("WORLDKEYS", "world_window", "row=%d state=0x%x feature=\"%s\" keys=%d result=%s", c.row,
                          c.state, c.feature.c_str(), g_state.keys, why);
}

void carousel_tick() {
    const Carousel now = read_carousel();
    if (now.preview && (!g_carousel.preview || now.locked_world != g_carousel.locked_world)) log_preview(now);
    g_map_ticks = (now.world_map != 0 && now.world_map == g_carousel.world_map) ? g_map_ticks + 1 : 0;
    g_settled = (now.map != 0 && now.map == g_carousel.map && now.locked_world == g_carousel.locked_world &&
                 now.preview == g_carousel.preview)
                    ? g_settled + 1 : 0;
    g_carousel = now;
    if (g_open_ticks == 0) return;
    /* The window goes first (worldkeys_map.cpp taps its close button), so that
     * the padlock animation is seen. No key is spent if it does not. */
    const int idx = g_open_world;
    if (!now.top_bar || now.locked_world != idx || g_settled < kSettledTicks) {
        if (--g_open_ticks == 0) {
            std::printf("pvz2: [worldkeys] [!] the preview window did not close; no key was spent\n");
            pvz2_event_log_printf("WORLDKEYS", "map_unlock", "world=%s result=WINDOW_NOT_CLOSED", kWorlds[idx]);
        }
        return;
    }
    g_open_ticks = 0;
    if (is_unlocked(g_state, idx) || pvz2_worldkeys_open_world(kWorlds[idx]) != 1) return;
    /* Before the feature is granted: UnlockWorlds skips worlds already open. */
    const char *why = play_original_unlock(now);
    std::printf("pvz2: [worldkeys] key used on the map: '%s' (%s)\n", kWorlds[idx],
                why == nullptr ? "original unlock played" : why);
    pvz2_event_log_printf("WORLDKEYS", "map_unlock", "world=%s result=%s", kWorlds[idx], why == nullptr ? "OK" : why);
}

}  // namespace

extern "C" int pvz2_worldkeys_session_begin(const char *userdata_dir) {
    if (!pvz2_config()->worldkeys_keysplosion) return 0;
    if (userdata_dir == nullptr || userdata_dir[0] == '\0') {
        std::printf("pvz2: [worldkeys] enabled but userdata path is empty; skipped\n");
        return 0;
    }
    const char *version = pvz2native::sym().version;
    if (version == nullptr || std::strcmp(version, kSupportedVersion) != 0) {
        std::printf("pvz2: [worldkeys] NOT SUPPORTED on game version '%s' (feature ids are only "
                    "known for %s); World Keys inactive\n",
                    version != nullptr ? version : "?", kSupportedVersion);
        return 0;
    }
    g_userdata = userdata_dir;
    g_session_active = true;
    std::printf("pvz2: [worldkeys] Keysplosion 5.3.1 enabled (mod; [mods] keysplosion = 0 is the original game)\n");
    pvz2_event_log_printf("WORLDKEYS", "session_begin", "version=%s userdata=\"%s\"", version, userdata_dir);
    const int rc = process_profile(g_userdata);
    load_state(g_userdata, &g_state);
    return rc;
}

extern "C" void pvz2_worldkeys_frame_tick(int frame_index) {
    if (!g_session_active || !pvz2_config()->worldkeys_keysplosion) return;
    if (frame_index % 30 == 0) poll_test_open();
    carousel_tick();
    if (!g_live_queue.empty()) run_live_queue();
    if (frame_index <= 0 || frame_index % 600 != 0) return; /* every ~10 s */
    /* Mid-session: the game rewrites pp.dat after a level. When the first
     * Gargantuar victory appears, claim the keys now (state file only -- pp.dat
     * belongs to the game while it runs). */
    State state;
    if (!load_state(g_userdata, &state) || state.claimed) return;
    std::vector<std::uint8_t> pp;
    if (!read_file(g_userdata + "/pp.dat", &pp)) return;
    PlayerSave save = read_player_save(pp);
    if (!save.parsed || !save.gargantuar_won) return;
    state.claimed = true;
    state.keys += kKeysplosionKeys;
    if (save_state(g_userdata, state)) {
        g_state = state;
        std::printf("pvz2: [worldkeys] Keysplosion! Egypt Gargantuar (Day 6) defeated: +%d World Keys "
                    "(use them on the world map)\n",
                    kKeysplosionKeys);
        pvz2_event_log_printf("WORLDKEYS", "keysplosion", "detected in pp.dat during play: +%d keys (total=%d)",
                              kKeysplosionKeys, state.keys);
    }
}

extern "C" void pvz2_worldkeys_session_end(void) {
    if (!g_session_active) return;
    g_session_active = false;
    g_live_queue.clear();
    g_carousel = Carousel{};
    g_open_ticks = 0;
    /* Nothing is written into the game's save here: the game owns pp.dat
     * while it runs, and opened worlds are applied before the next start. */
}

extern "C" int pvz2_worldkeys_level_victory(const char *level_id) {
    if (!g_session_active) return 0;
    /* M0.8.55: a correlation scope ties the victory event to the state write. */
    pvz2_event_log_begin("WORLDKEYS", "victory_begin", "level=%s keys=%d",
                         level_id != nullptr ? level_id : "?", g_state.keys);
    const int rc = api_grant_victory(level_id, g_userdata, &g_state);
    pvz2_event_log_end("WORLDKEYS", "victory_end", "level=%s result=%d keys=%d",
                       level_id != nullptr ? level_id : "?", rc, g_state.keys);
    return rc;
}

extern "C" int pvz2_worldkeys_open_world(const char *world_id) {
    if (!g_session_active) return -1;
    /* M0.8.55: correlation scope: begin, open_world, state write, end. */
    pvz2_event_log_begin("WORLDKEYS", "open_world_begin", "world=%s keys=%d",
                         world_id != nullptr ? world_id : "?", g_state.keys);
    const int idx = world_index(world_id);
    const bool was_open = is_unlocked(g_state, idx);
    const int rc = api_open_world(world_id, g_userdata, &g_state);
    if (rc == 1 && !was_open) {
        g_live_result = 0;
        g_live_queue.push_back(idx);
    }
    pvz2_event_log_end("WORLDKEYS", "open_world_end", "world=%s result=%d keys_left=%d",
                       world_id != nullptr ? world_id : "?", rc, g_state.keys);
    return rc;
}

extern "C" float pvz2_worldkeys_map_fade(void) { return g_session_active ? read_fade() : 0.0f; }

extern "C" int pvz2_worldkeys_map_view(int *keys) {
    if (!g_session_active || !g_state.claimed) return PVZ2_WORLDKEYS_MAP_NONE;
    *keys = g_state.keys;
    if (g_carousel.top_bar) return g_map_ticks >= kBarTicks ? PVZ2_WORLDKEYS_MAP_COUNTER : PVZ2_WORLDKEYS_MAP_NONE;
    return g_carousel.preview && g_open_ticks == 0 && g_state.keys > 0 &&
                   g_carousel.locked_world >= 0 && !is_unlocked(g_state, g_carousel.locked_world)
               ? PVZ2_WORLDKEYS_MAP_USE_KEY : PVZ2_WORLDKEYS_MAP_NONE;
}

extern "C" void pvz2_worldkeys_map_use_key(void) {
    g_open_world = g_carousel.locked_world;
    if (g_open_world >= 0) g_open_ticks = kCloseTicks;
}

extern "C" int pvz2_worldkeys_live_result(void) { return g_live_result; }

extern "C" int pvz2_worldkeys_keys_held(void) { return g_session_active ? g_state.keys : 0; }

extern "C" int pvz2_worldkeys_available(void) { return g_session_active ? 1 : 0; }

extern "C" int pvz2_worldkeys_claimed(void) {
    return (g_session_active && g_state.claimed) ? 1 : 0;
}

extern "C" int pvz2_worldkeys_is_unlocked(const char *world_id) {
    const int idx = world_index(world_id);
    if (idx < 0) return -1;
    return is_unlocked(g_state, idx) ? 1 : 0;
}

extern "C" int pvz2_worldkeys_selftest(const char *workdir) {
    if (workdir == nullptr || workdir[0] == '\0') return 1;
    const std::string root(workdir);
    std::error_code ec;
    std::filesystem::create_directories(root, ec);
    int checks = 0, failures = 0;
    auto check = [&](bool condition, const char *name) {
        ++checks;
        if (!condition) {
            ++failures;
            std::printf("worldkeys-selftest: FAIL %s\n", name);
        } else {
            std::printf("worldkeys-selftest: ok   %s\n", name);
        }
    };

    /* State machine checks on disposable directories. */
    const std::string a = root + "/state_a";
    const std::string b = root + "/state_b";
    std::filesystem::remove_all(a, ec);
    std::filesystem::remove_all(b, ec);
    State sa;
    load_state(a, &sa);

    check(is_unlocked(sa, 0) && !is_unlocked(sa, 1) && !is_unlocked(sa, 10),
          "new game starts in egypt; other 10 worlds locked");
    check(sa.keys == 0 && !sa.claimed, "fresh state has 0 keys and no Keysplosion");
    check(api_grant_victory("egypt5", a, &sa) == 0, "other level (egypt5) grants nothing");
    check(api_grant_victory("egypt8", a, &sa) == 0, "egypt8 is not the Gargantuar in 13.5.2: grants nothing");
    check(sa.keys == 0, "no keys before the Egypt Gargantuar");
    check(api_grant_victory("egypt6", a, &sa) == 1, "first Egypt Gargantuar (egypt6) victory triggers Keysplosion");
    check(sa.keys == 10 && sa.claimed, "Keysplosion grants 10 keys at once");
    check(api_grant_victory("egypt6", a, &sa) == 0 && sa.keys == 10, "replaying the Gargantuar grants no extra keys");
    check(api_grant_victory("egypt9", a, &sa) == 0 && sa.keys == 10, "other levels afterwards grant nothing");
    check(api_open_world("modern", a, &sa) == 1 && is_unlocked(sa, 10), "free choice: modern opened first");
    check(sa.keys == 9, "one key spent per opened world");
    check(!is_unlocked(sa, 1), "no linear obligation: pirate still locked");
    check(api_open_world("pirate", a, &sa) == 1 && sa.keys == 8, "free choice: pirate opened second");
    State reloaded;
    check(load_state(a, &reloaded), "state file reloads");
    check(reloaded.claimed && reloaded.keys == 8 && is_unlocked(reloaded, 10) && is_unlocked(reloaded, 1),
          "keys and unlocked worlds persist after restart");
    check(api_open_world("modern", a, &reloaded) == 1 && reloaded.keys == 8, "opening an opened world spends no key");
    int opened_ok = 0;
    for (int i = 1; i < kWorldCount; ++i) {
        if (!is_unlocked(reloaded, i) && api_open_world(kWorlds[i], a, &reloaded) == 1) ++opened_ok;
    }
    check(opened_ok == 8 && reloaded.keys == 0, "all 10 unlockable worlds opened with the 10 keys");
    bool all_open = true;
    for (int i = 0; i < kWorldCount; ++i) all_open = all_open && is_unlocked(reloaded, i);
    check(all_open, "all 11 worlds unlocked after spending ten keys");
    check(api_open_world("pirate", a, &reloaded) == 1 && reloaded.keys == 0, "no key goes negative");
    State sb;
    load_state(b, &sb);
    check(!sb.claimed && sb.keys == 0 && !is_unlocked(sb, 10), "second save is isolated (no shared keys/unlocks)");
    check(api_grant_victory("egypt6", b, &sb) == 1 && sb.keys == 10, "second save has its own Keysplosion");

    /* Profile flow on a disposable userdata copy holding a real pp.dat. */
    const std::string ud = root + "/userdata";
    if (std::filesystem::exists(ud + "/pp.dat", ec)) {
        std::printf("worldkeys-selftest: profile flow on disposable userdata copy (pp.dat)\n");
        std::vector<std::uint8_t> before;
        read_file(ud + "/pp.dat", &before);
        const PlayerSave s0 = read_player_save(before);
        check(s0.parsed, "pp.dat parses (PlayerInfo gf/wmed)");
        check(process_profile(ud) == 0, "profile flow runs");
        State ps;
        check(load_state(ud, &ps), "profile state file loads");
        if (s0.gargantuar_won) {
            check(ps.claimed, "save with the Egypt Gargantuar completed claims Keysplosion");
            const int had = ps.keys;
            check(api_open_world("modern", ud, &ps) == 1 && api_open_world("pirate", ud, &ps) == 1,
                  "free world choice on the copy (modern, pirate)");
            check(ps.keys == had - 2 || had < 2, "two keys spent on the copy");
            check(process_profile(ud) == 0, "profile flow writes the opened worlds into pp.dat");
            std::vector<std::uint8_t> after;
            read_file(ud + "/pp.dat", &after);
            const PlayerSave s1 = read_player_save(after);
            check(s1.parsed && has_feature(s1, 114) && has_feature(s1, 105),
                  "pp.dat gf now has modern_stargate_start (114) and pirate_stargate_start (105)");
            check(s1.features.size() >= s0.features.size() + 2, "no existing feature was lost");
            check(std::filesystem::exists(ud + "/pp.dat.bak-worldkeys", ec), "pp.dat backup created");
            const std::size_t count_after = s1.features.size();
            check(process_profile(ud) == 0, "second run is idempotent");
            std::vector<std::uint8_t> again;
            read_file(ud + "/pp.dat", &again);
            check(read_player_save(again).features.size() == count_after, "no duplicate feature ids");
        } else {
            check(!ps.claimed && ps.keys == 0, "save without the Egypt Gargantuar completed does not claim Keysplosion");
        }
    }

    std::printf("worldkeys-selftest: %s (%d checks, %d failures)\n", failures == 0 ? "PASS" : "FAIL", checks,
                failures);
    return failures == 0 ? 0 : 1;
}
