// SPDX-License-Identifier: MIT
/* Local store catalog for the original PvZ 2 store.
 *
 * The engine reads MARKET_SCHEDULE.RTON from the read-only OBB (RSG package
 * group 456 on 8.8.1). That RTON defines one SoftCurrency + SoftCost per
 * scheduled product, and the original store UI and purchase path use those
 * values for coins/gems and consumable offers. This module lets a profile
 * override those two fields per product without touching the OBB or the
 * original saves:
 *
 *   1. The engine decompresses the RSG group through libz.so. Our zlib hooks
 *      call maybe_patch_market_schedule() (contiguous output) or
 *      maybe_patch_market_schedule_in_memory() (large chunked output) with
 *      the decompressed guest memory.
 *   2. We locate the original MARKET_SCHEDULE RTON, parse only enough of it
 *      to locate each ScheduledProducts entry's SoftCurrency, SoftCost,
 *      MaxPurchase, Sku and Comment token byte ranges, and apply the catalog.
 *   3. The rewritten RTON is written back over the same in-memory file slot;
 *      the engine parses it normally. No hook changes store navigation, layout,
 *      art, or the purchase rules.
 *
 * Plants-tab direct unlocks (Category "Plants", SKU *.nonconsume*) are the
 * one deliberate exception: 8.8.1 ships every plant unlock with an empty
 * currency and SoftCost -1, and the Plants tab derives the soft price from
 * the SKU suffix (.g100 = 100 gems, .m100 = mints, .t5 = real-money tier).
 * Those unlocks get a local gem price (default 100 gems): SoftCurrency,
 * SoftCost and MaxPurchase become gems/100/0, and the SKU suffix becomes
 * .g100. The original store then shows the gem badge, asks for the normal
 * confirmation and delivers the plant through its own flow, paying with the
 * profile's gems. Real-money bundles, currency packs, costumes and every
 * other real-money product stay refused.
 *
 * Safety invariants:
 *   - Original soft entries are eligible only when SoftCurrency is coins/gems
 *     and SoftCost > 0. Unlisted premium entries are never changed.
 *   - A catalog line has exactly one currency and one positive price.
 *   - Existing original prices stay byte-for-byte unchanged unless a catalog
 *     line explicitly gives a different currency or price for that market ID.
 *   - When [store] catalog is empty, <userdata>/store_catalog.ini is used and
 *     generated from the original OBB products if it does not exist yet.
 *   - SoftCurrency tokens use existing table references (0x91/0x93) valid at
 *     that stream position. When an override grows the RTON, the developer
 *     Comment strings are shortened (never added/removed) so shared string
 *     table indices and the original file size stay valid.
 */

#include <pvz2native/config.h>
#include <pvz2native/diagnostics/event_log.h>
#include <pvz2native/runtime/store_catalog.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace pvz2native::store_catalog {
namespace {

constexpr std::size_t kMinScheduleBuffer = 2u * 1024u * 1024u;
constexpr const char kScheduleNeedle[] = "MarketScheduleEntries";
constexpr std::size_t kScheduleNeedleLen = sizeof(kScheduleNeedle) - 1;
constexpr std::uint8_t kRtonMagic[8] = {'R', 'T', 'O', 'N', 1, 0, 0, 0};
constexpr std::uint64_t kMaxPrice = 100000000ull;

std::mutex g_store_mutex;

std::string trim(std::string_view value) {
    std::size_t begin = 0;
    std::size_t end = value.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(value[begin]))) ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1]))) --end;
    return std::string(value.substr(begin, end - begin));
}

std::string lower(std::string value) {
    for (char &c : value) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}

bool is_coins_or_gems(const std::string &currency) {
    return currency == "coins" || currency == "gems";
}

bool valid_availability(const std::string &value) {
    return value == "active" || value == "always" || value == "seasonal" ||
           value == "legacy" || value == "disabled";
}

bool valid_exchange(const std::string &value) {
    return value == "none" || value == "coins_to_gems" || value == "gems_to_coins";
}

bool valid_type(const std::string &value) {
    if (value.empty()) return false;
    for (char c : value) {
        if (!(std::islower(static_cast<unsigned char>(c)) ||
              std::isdigit(static_cast<unsigned char>(c)) || c == '_')) {
            return false;
        }
    }
    return true;
}

bool convertible_real_money_category(const std::string &category) {
    return category == "Plants" || category == "Upgrades" || category == "Pinatas" ||
           category == "Coins" || category == "Gems" || category == "QuickCoins" ||
           category == "QuickGems" || category == "QuickSprouts" ||
           category == "QuickGauntlets" || category == "QuickFuel" || category == "Tickets" ||
           category == "Tutorial" || category == "Tutorial50MB";
}


void put_varint(std::vector<std::uint8_t> &out, std::uint64_t value) {
    while (value >= 0x80) {
        out.push_back(static_cast<std::uint8_t>((value & 0x7Fu) | 0x80u));
        value >>= 7;
    }
    out.push_back(static_cast<std::uint8_t>(value));
}

std::vector<std::uint8_t> make_text_value(const std::string &text, std::uint8_t tag) {
    std::vector<std::uint8_t> out;
    out.push_back(tag);
    put_varint(out, text.size());
    out.insert(out.end(), text.begin(), text.end());
    return out;
}

struct Rule {
    std::string currency;
    std::int64_t price = 0;
    /* Optional catalog metadata (M0.8.65). It documents and validates the
     * product; the store only uses currency and price for the purchase. */
    std::string category;
    std::string availability = "active";
    std::string type = "other";
    std::string exchange = "none";
};

using RuleMap = std::unordered_map<std::string, Rule>;

struct SkuToken {
    std::size_t begin = 0;
    std::size_t end = 0;
    std::uint8_t tag = 0;
    std::string text;
};

struct ProductData {
    std::vector<std::string> skus;
    std::vector<SkuToken> sku_tokens;
    std::string category;
    std::string currency;
    std::int64_t cost = 0;
    bool has_currency = false;
    bool has_cost = false;
    std::size_t currency_begin = 0;
    std::size_t currency_end = 0;
    /* Shared-table sizes at the SoftCurrency token. RTON string table
     * references are streaming: a 0x91/0x93 token may only name a string that
     * was appended earlier in the file. */
    std::size_t currency_s90_limit = 0;
    std::size_t currency_s92_limit = 0;
    std::size_t cost_begin = 0;
    std::size_t cost_end = 0;
    std::uint8_t currency_tag = 0;
    std::uint8_t cost_tag = 0;
    /* MaxPurchase: 0 marks an unlimited soft-currency purchase in the
     * original gemium plant offers; 8.8.1's always-on Plants entry has -1. */
    bool has_max_purchase = false;
    std::int64_t max_purchase = 0;
    std::size_t max_purchase_begin = 0;
    std::size_t max_purchase_end = 0;
    /* Developer-only Comment string. It is shortened only when a price,
     * currency or plant-SKU override would otherwise grow the RTON past the
     * original file size; the token tag is preserved so the shared string
     * table count is unchanged. If a short Comment cannot absorb the growth,
     * bytes are borrowed from an unused Comment of another product. */
    std::string comment;
    bool has_comment = false;
    std::size_t comment_begin = 0;
    std::size_t comment_end = 0;
    std::uint8_t comment_tag = 0;
};

struct EntryData {
    std::int64_t start = 0;
    std::int64_t end = 0;
    bool has_start = false;
    bool has_end = false;
    std::vector<ProductData> products;
};

bool entry_is_active(const EntryData &entry, std::int64_t now) {
    if (!entry.has_start || !entry.has_end) return false;
    if (entry.start == 0 && entry.end == 0) return true;
    return entry.start <= now && now <= entry.end;
}

struct KeyInfo {
    bool terminator = false;
    std::string text;
};

struct ValueInfo {
    enum class Type { Other, String, Int, Bool };
    Type type = Type::Other;
    std::string text;
    std::int64_t integer = 0;
};

/* Streaming RTON walker. It keeps the two shared string tables so string
 * references are resolved exactly like the RTON decoder does, but it never
 * materializes the whole 17 MB generic tree: only ScheduledProducts fields
 * are retained. Every token it does not need is skipped with the same payload
 * layout as tools/rton_dump.py. */
class ScheduleParser {
public:
    ScheduleParser(const std::uint8_t *data, std::size_t size)
        : data_(data), size_(size) {}

    bool parse() {
        if (!take(kRtonMagic, sizeof(kRtonMagic))) return fail("RTON header");
        KeyInfo key;
        while (true) {
            if (!read_key(key)) return false;
            if (key.terminator) break;
            if (key.text == "objects") {
                if (!parse_objects_array()) return false;
            } else if (!parse_value(nullptr, 1)) {
                return false;
            }
        }
        if (!take("DONE", 4)) return fail("DONE");
        end_offset_ = pos_;
        return true;
    }

    bool ok() const { return ok_; }
    const std::vector<EntryData> &entries() const { return entries_; }
    const std::vector<std::string> &strings90() const { return strings90_; }
    const std::vector<std::string> &strings92() const { return strings92_; }
    std::size_t end_offset() const { return end_offset_; }

private:
    const std::uint8_t *data_;
    std::size_t size_;
    std::size_t pos_ = 0;
    std::size_t end_offset_ = 0;
    bool ok_ = true;
    std::vector<std::string> strings90_;
    std::vector<std::string> strings92_;
    std::vector<EntryData> entries_;

    bool fail(const char *what) {
        if (ok_) {
            std::printf("pvz2: [store] RTON parse failed at %zu (%s)\n", pos_, what);
        }
        ok_ = false;
        return false;
    }

    bool take(const void *expected, std::size_t len) {
        if (pos_ + len > size_) return false;
        if (expected != nullptr && std::memcmp(data_ + pos_, expected, len) != 0) return false;
        pos_ += len;
        return true;
    }

    bool skip_bytes(std::size_t len) {
        if (pos_ + len > size_) return false;
        pos_ += len;
        return true;
    }

    bool u8(std::uint8_t &out) {
        if (pos_ + 1 > size_) return false;
        out = data_[pos_++];
        return true;
    }

    bool varint(std::uint64_t &out) {
        out = 0;
        int shift = 0;
        while (true) {
            std::uint8_t byte = 0;
            if (!u8(byte)) return false;
            out |= static_cast<std::uint64_t>(byte & 0x7Fu) << shift;
            if ((byte & 0x80u) == 0) return true;
            shift += 7;
            if (shift > 63) return false;
        }
    }

    bool read_plain_text(std::string &out) {
        std::uint64_t len = 0;
        if (!varint(len) || len > size_ - pos_) return false;
        out.assign(reinterpret_cast<const char *>(data_ + pos_), static_cast<std::size_t>(len));
        pos_ += static_cast<std::size_t>(len);
        return true;
    }

    bool skip_rtid() {
        std::uint8_t kind = 0;
        if (!u8(kind)) return false;
        if (kind == 0) return true;
        if (kind == 1) {
            std::uint64_t ignored = 0;
            return varint(ignored) && varint(ignored) && skip_bytes(4);
        }
        if (kind == 2) {
            std::uint64_t ignored = 0;
            std::string text;
            return varint(ignored) && read_plain_text(text) && varint(ignored) && varint(ignored) &&
                   skip_bytes(4);
        }
        if (kind == 3) {
            std::uint64_t ignored = 0;
            std::string text;
            return varint(ignored) && read_plain_text(text) && varint(ignored) &&
                   read_plain_text(text);
        }
        return false;
    }

    bool read_key(KeyInfo &out) {
        out.terminator = false;
        out.text.clear();
        std::uint8_t kind = 0;
        if (!u8(kind)) return false;
        switch (kind) {
            case 0xFF:
                out.terminator = true;
                return true;
            case 0x02:
                out.text = "*";
                return true;
            case 0x81:
                return read_plain_text(out.text);
            case 0x82: {
                std::uint64_t ignored = 0;
                return varint(ignored) && read_plain_text(out.text);
            }
            case 0x83:
                return skip_rtid();
            case 0x84:
                out.text = "RTID(0)";
                return true;
            case 0x87: {
                std::uint8_t ignored_byte = 0;
                std::string ignored_text;
                std::uint64_t ignored_size = 0;
                return u8(ignored_byte) && read_plain_text(ignored_text) && varint(ignored_size);
            }
            case 0x90:
                if (!read_plain_text(out.text)) return false;
                strings90_.push_back(out.text);
                return true;
            case 0x91: {
                std::uint64_t index = 0;
                if (!varint(index) || index >= strings90_.size()) return false;
                out.text = strings90_[static_cast<std::size_t>(index)];
                return true;
            }
            case 0x92: {
                std::uint64_t ignored = 0;
                if (!varint(ignored) || !read_plain_text(out.text)) return false;
                strings92_.push_back(out.text);
                return true;
            }
            case 0x93: {
                std::uint64_t index = 0;
                if (!varint(index) || index >= strings92_.size()) return false;
                out.text = strings92_[static_cast<std::size_t>(index)];
                return true;
            }
            default:
                return false;
        }
    }

    bool parse_object_entries(int depth) {
        if (depth > 64) return false;
        KeyInfo key;
        while (true) {
            if (!read_key(key)) return false;
            if (key.terminator) return true;
            if (!parse_value(nullptr, depth + 1)) return false;
        }
    }

    bool parse_array_entries(int depth) {
        if (depth > 64) return false;
        std::uint8_t marker = 0;
        std::uint64_t count = 0;
        if (!u8(marker) || marker != 0xFD || !varint(count)) return false;
        for (std::uint64_t i = 0; i < count; ++i) {
            if (!parse_value(nullptr, depth + 1)) return false;
        }
        return u8(marker) && marker == 0xFE;
    }

    bool parse_value(ValueInfo *out, int depth) {
        if (depth > 96) return false;
        if (out != nullptr) *out = ValueInfo{};
        std::uint8_t kind = 0;
        if (!u8(kind)) return false;
        auto set_int = [&](std::int64_t value) {
            if (out != nullptr) {
                out->type = ValueInfo::Type::Int;
                out->integer = value;
            }
            return true;
        };
        auto set_string = [&](std::string value) {
            if (out != nullptr) {
                out->type = ValueInfo::Type::String;
                out->text = std::move(value);
            }
            return true;
        };
        switch (kind) {
            case 0x00:
            case 0x01:
                if (out != nullptr) out->type = ValueInfo::Type::Bool;
                return true;
            case 0x02:
                return true;
            case 0x08:
            case 0x0A: {
                std::uint8_t byte = 0;
                if (!u8(byte)) return false;
                return set_int(kind == 0x08 ? static_cast<std::int8_t>(byte) : byte);
            }
            case 0x09:
            case 0x0B:
            case 0x11:
            case 0x13:
            case 0x21:
            case 0x23:
            case 0x27:
            case 0x41:
            case 0x43:
            case 0x47:
                return set_int(0);
            case 0x10:
            case 0x12: {
                std::int16_t value = 0;
                if (pos_ + 2 > size_) return false;
                std::memcpy(&value, data_ + pos_, 2);
                pos_ += 2;
                return set_int(kind == 0x12 ? static_cast<std::uint16_t>(value) : value);
            }
            case 0x20:
            case 0x26: {
                std::uint32_t value = 0;
                if (pos_ + 4 > size_) return false;
                std::memcpy(&value, data_ + pos_, 4);
                pos_ += 4;
                return set_int(kind == 0x20 ? static_cast<std::int32_t>(value) : value);
            }
            case 0x22:
                return skip_bytes(4);
            case 0x24:
            case 0x28:
            case 0x44:
            case 0x48: {
                std::uint64_t value = 0;
                if (!varint(value)) return false;
                return set_int(static_cast<std::int64_t>(value));
            }
            case 0x25:
            case 0x45: {
                std::uint64_t raw = 0;
                if (!varint(raw)) return false;
                const std::uint64_t decoded = (raw >> 1) ^ (0u - (raw & 1u));
                return set_int(static_cast<std::int64_t>(decoded));
            }
            case 0x40:
            case 0x46: {
                std::uint64_t value = 0;
                if (pos_ + 8 > size_) return false;
                std::memcpy(&value, data_ + pos_, 8);
                pos_ += 8;
                return set_int(static_cast<std::int64_t>(value));
            }
            case 0x42:
                return skip_bytes(8);
            case 0x81: {
                std::string text;
                return read_plain_text(text) && set_string(std::move(text));
            }
            case 0x82: {
                std::uint64_t ignored = 0;
                std::string text;
                return varint(ignored) && read_plain_text(text) && set_string(std::move(text));
            }
            case 0x83:
                return skip_rtid();
            case 0x84:
                return true;
            case 0x85:
                return parse_object_entries(depth);
            case 0x86:
                return parse_array_entries(depth);
            case 0x87: {
                std::uint8_t ignored_byte = 0;
                std::string ignored_text;
                std::uint64_t ignored_size = 0;
                return u8(ignored_byte) && read_plain_text(ignored_text) && varint(ignored_size);
            }
            case 0x90: {
                std::string text;
                if (!read_plain_text(text)) return false;
                strings90_.push_back(text);
                return set_string(std::move(text));
            }
            case 0x91: {
                std::uint64_t index = 0;
                if (!varint(index) || index >= strings90_.size()) return false;
                return set_string(strings90_[static_cast<std::size_t>(index)]);
            }
            case 0x92: {
                std::uint64_t ignored = 0;
                std::string text;
                if (!varint(ignored) || !read_plain_text(text)) return false;
                strings92_.push_back(text);
                return set_string(std::move(text));
            }
            case 0x93: {
                std::uint64_t index = 0;
                if (!varint(index) || index >= strings92_.size()) return false;
                return set_string(strings92_[static_cast<std::size_t>(index)]);
            }
            case 0xBC: {
                std::uint8_t byte = 0;
                if (!u8(byte)) return false;
                if (out != nullptr) out->type = ValueInfo::Type::Bool;
                return true;
            }
            default:
                return false;
        }
    }

    bool parse_objects_array() {
        std::uint8_t tag = 0;
        std::uint8_t marker = 0;
        std::uint64_t count = 0;
        if (!u8(tag) || tag != 0x86 || !u8(marker) || marker != 0xFD || !varint(count)) {
            return fail("objects array");
        }
        for (std::uint64_t i = 0; i < count; ++i) {
            if (!parse_object_record()) return false;
        }
        if (!u8(marker) || marker != 0xFE) return fail("objects end");
        return true;
    }

    bool parse_object_record() {
        std::uint8_t tag = 0;
        if (!u8(tag) || tag != 0x85) return fail("object record");
        KeyInfo key;
        while (true) {
            if (!read_key(key)) return false;
            if (key.terminator) return true;
            if (key.text == "objdata") {
                std::uint8_t obj_tag = 0;
                if (!u8(obj_tag) || obj_tag != 0x85) return fail("objdata");
                if (!parse_objdata()) return false;
            } else if (!parse_value(nullptr, 1)) {
                return false;
            }
        }
    }

    bool parse_objdata() {
        KeyInfo key;
        while (true) {
            if (!read_key(key)) return false;
            if (key.terminator) return true;
            if (key.text == "MarketScheduleEntries") {
                if (!parse_entries()) return false;
            } else if (!parse_value(nullptr, 1)) {
                return false;
            }
        }
    }

    bool parse_entries() {
        std::uint8_t tag = 0;
        std::uint8_t marker = 0;
        std::uint64_t count = 0;
        if (!u8(tag) || tag != 0x86 || !u8(marker) || marker != 0xFD || !varint(count)) {
            return fail("MarketScheduleEntries");
        }
        entries_.reserve(static_cast<std::size_t>(count));
        for (std::uint64_t i = 0; i < count; ++i) {
            if (!u8(tag) || tag != 0x85) return fail("schedule entry");
            EntryData entry;
            KeyInfo key;
            while (true) {
                if (!read_key(key)) return false;
                if (key.terminator) break;
                if (key.text == "StartDateTime" || key.text == "EndDateTime") {
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::Int) {
                        if (key.text == "StartDateTime") {
                            entry.start = value.integer;
                            entry.has_start = true;
                        } else {
                            entry.end = value.integer;
                            entry.has_end = true;
                        }
                    }
                } else if (key.text == "ScheduledProducts") {
                    if (!parse_products(entry)) return false;
                } else if (!parse_value(nullptr, 1)) {
                    return false;
                }
            }
            entries_.push_back(std::move(entry));
        }
        if (!u8(marker) || marker != 0xFE) return fail("schedule end");
        return true;
    }

    bool parse_string_array(std::vector<std::string> &out, std::vector<SkuToken> *tokens = nullptr) {
        std::size_t rewind = pos_;
        std::uint8_t tag = 0;
        std::uint8_t marker = 0;
        std::uint64_t count = 0;
        if (u8(tag) && tag == 0x86 && u8(marker) && marker == 0xFD && varint(count)) {
            for (std::uint64_t i = 0; i < count; ++i) {
                const std::size_t begin = pos_;
                const std::uint8_t value_tag = pos_ < size_ ? data_[pos_] : 0;
                ValueInfo value;
                if (!parse_value(&value, 1)) return false;
                if (value.type == ValueInfo::Type::String) {
                    if (tokens != nullptr) {
                        tokens->push_back(SkuToken{begin, pos_, value_tag, value.text});
                    }
                    out.push_back(std::move(value.text));
                }
            }
            if (!u8(marker) || marker != 0xFE) return false;
            return true;
        }
        pos_ = rewind;
        const std::size_t begin = pos_;
        const std::uint8_t value_tag = pos_ < size_ ? data_[pos_] : 0;
        ValueInfo value;
        if (!parse_value(&value, 1)) return false;
        if (value.type == ValueInfo::Type::String) {
            if (tokens != nullptr) tokens->push_back(SkuToken{begin, pos_, value_tag, value.text});
            out.push_back(std::move(value.text));
        }
        return true;
    }

    bool parse_products(EntryData &entry) {
        std::uint8_t tag = 0;
        std::uint8_t marker = 0;
        std::uint64_t count = 0;
        if (!u8(tag) || tag != 0x86 || !u8(marker) || marker != 0xFD || !varint(count)) {
            return fail("ScheduledProducts");
        }
        for (std::uint64_t i = 0; i < count; ++i) {
            if (!u8(tag) || tag != 0x85) return fail("product");
            ProductData product;
            KeyInfo key;
            while (true) {
                if (!read_key(key)) return false;
                if (key.terminator) break;
                if (key.text == "Category") {
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::String) product.category = std::move(value.text);
                } else if (key.text == "SoftCurrency") {
                    const std::size_t begin = pos_;
                    const std::size_t s90_limit = strings90_.size();
                    const std::size_t s92_limit = strings92_.size();
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::String) {
                        product.currency = std::move(value.text);
                        product.has_currency = true;
                        product.currency_begin = begin;
                        product.currency_end = pos_;
                        product.currency_tag = data_[begin];
                        product.currency_s90_limit = s90_limit;
                        product.currency_s92_limit = s92_limit;
                    }
                } else if (key.text == "SoftCost") {
                    const std::size_t begin = pos_;
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::Int) {
                        product.cost = value.integer;
                        product.has_cost = true;
                        product.cost_begin = begin;
                        product.cost_end = pos_;
                        product.cost_tag = data_[begin];
                    }
                } else if (key.text == "MaxPurchase") {
                    const std::size_t begin = pos_;
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::Int) {
                        product.max_purchase = value.integer;
                        product.has_max_purchase = true;
                        product.max_purchase_begin = begin;
                        product.max_purchase_end = pos_;
                    }
                } else if (key.text == "Comment") {
                    const std::size_t begin = pos_;
                    ValueInfo value;
                    if (!parse_value(&value, 1)) return false;
                    if (value.type == ValueInfo::Type::String && pos_ > begin) {
                        const std::uint8_t tag = data_[begin];
                        if (tag == 0x81 || tag == 0x90) {
                            product.comment = std::move(value.text);
                            product.has_comment = true;
                            product.comment_begin = begin;
                            product.comment_end = pos_;
                            product.comment_tag = tag;
                        }
                    }
                } else if (key.text == "Sku") {
                    if (!parse_string_array(product.skus, &product.sku_tokens)) return false;
                } else if (!parse_value(nullptr, 1)) {
                    return false;
                }
            }
            if (product.currency_tag == 0x90 && !product.skus.empty()) {
                std::printf("pvz2: [store] product with table-token SoftCurrency: %s\n",
                    product.skus.front().c_str());
            }
            entry.products.push_back(std::move(product));
        }
        return u8(marker) && marker == 0xFE;
    }
};

std::string canonical_sku(const std::vector<std::string> &skus) {
    for (const std::string &sku : skus) {
        if (sku.find(".android.") != std::string::npos) return sku;
    }
    return skus.empty() ? std::string() : skus.front();
}

bool eligible_soft_product(const ProductData &product) {
    return product.has_currency && product.has_cost && is_coins_or_gems(product.currency) &&
           product.cost > 0;
}

/* The original "Plants" tab sells direct plant unlocks (SKU *.nonconsume*).
 * On 8.8.1 the OBB schedule stores all of them with an empty currency and
 * SoftCost -1, which sends them to Google Play billing. Giving those entries
 * a local coin/gem price keeps the original store UI, purchase path and
 * plant delivery, using only the game's own currency. Consumable bundles,
 * currency packs and every other real-money product stay refused. */
constexpr std::int64_t kPlantUnlockDefaultGems = 100;

bool is_plant_unlock_product(const ProductData &product) {
    if (product.category != "Plants") return false;
    for (const std::string &sku : product.skus) {
        if (sku.find(".nonconsume") != std::string::npos) return true;
    }
    return false;
}

/* The original gem packs are real-money products (SoftCurrency "none",
 * SoftCost 0). They are the only original products whose delivery grants
 * gems. A local profile may turn them into a coin -> gem exchange: the
 * product keeps its original delivery, but its price becomes coins. This is
 * opt-in through the catalog; premium bundles and every other "none" product
 * stay refused. */
bool is_gem_exchange_product(const ProductData &product) {
    /* "Gems" is the normal Currency tab group; "QuickGems" is the same
     * offer shown in the quick-store/Resources tab. Both use the same SKUs. */
    if (product.category != "Gems" && product.category != "QuickGems") return false;
    for (const std::string &sku : product.skus) {
        if (sku.find(".gems.") != std::string::npos &&
            sku.find(".consume") != std::string::npos) {
            return true;
        }
    }
    return false;
}

/* Default exchange rate: 100 coins per gem. A catalog line for the same SKU
 * overrides this price. */
bool default_gem_exchange_rule(const ProductData &product, Rule &out) {
    if (!is_gem_exchange_product(product)) return false;
    for (const std::string &sku : product.skus) {
        const std::string marker = ".gems.";
        const std::size_t pos = sku.find(marker);
        if (pos == std::string::npos) continue;
        std::size_t begin = pos + marker.size();
        std::size_t end = begin;
        while (end < sku.size() && std::isdigit(static_cast<unsigned char>(sku[end]))) ++end;
        if (end == begin) continue;
        const long long gems = std::strtoll(sku.substr(begin, end - begin).c_str(), nullptr, 10);
        if (gems <= 0 || gems > 1000000) continue;
        out.currency = "coins";
        out.price = gems * 100;
        return true;
    }
    return false;
}

bool find_rule_for_product(const ProductData &product, const RuleMap &rules, std::string *matched_key,
                           const Rule **matched_rule, int *distinct_rules) {
    if (matched_key != nullptr) matched_key->clear();
    if (matched_rule != nullptr) *matched_rule = nullptr;
    if (distinct_rules != nullptr) *distinct_rules = 0;
    std::string first_key;
    Rule first_rule;
    bool have_first = false;
    std::vector<std::string> seen;
    for (const std::string &sku : product.skus) {
        auto it = rules.find(sku);
        if (it == rules.end()) continue;
        if (std::find(seen.begin(), seen.end(), sku) != seen.end()) continue;
        seen.push_back(sku);
        if (!have_first) {
            first_key = sku;
            first_rule = it->second;
            have_first = true;
        } else if (it->second.currency != first_rule.currency || it->second.price != first_rule.price) {
            if (distinct_rules != nullptr) *distinct_rules = 2;
            if (matched_key != nullptr) *matched_key = first_key;
            if (matched_rule != nullptr) *matched_rule = &it->second;
            return true;
        }
    }
    if (!have_first) return false;
    if (distinct_rules != nullptr) *distinct_rules = 1;
    if (matched_key != nullptr) *matched_key = first_key;
    if (matched_rule != nullptr) {
        auto it = rules.find(first_key);
        *matched_rule = it == rules.end() ? nullptr : &it->second;
    }
    return true;
}

bool make_currency_bytes(const std::string &currency, const std::vector<std::string> &s90,
                         std::size_t s90_limit, const std::vector<std::string> &s92,
                         std::size_t s92_limit, std::vector<std::uint8_t> &out) {
    out.clear();
    std::vector<std::uint8_t> best;
    const std::size_t s90_end = std::min(s90_limit, s90.size());
    for (std::size_t i = 0; i < s90_end; ++i) {
        if (s90[i] != currency) continue;
        std::vector<std::uint8_t> candidate;
        candidate.push_back(0x91);
        put_varint(candidate, i);
        best = std::move(candidate);
        break;
    }
    const std::size_t s92_end = std::min(s92_limit, s92.size());
    for (std::size_t i = 0; i < s92_end; ++i) {
        if (s92[i] != currency) continue;
        std::vector<std::uint8_t> candidate;
        candidate.push_back(0x93);
        put_varint(candidate, i);
        if (best.empty() || candidate.size() < best.size()) best = std::move(candidate);
        break;
    }
    /* The 8.8.1 RTON writer never emits plain-string value tokens (0x81): every
     * SoftCurrency value is a shared-table reference (0x91/0x93) or an append
     * token (0x90). Only use a reference to a string that already exists in
     * the table at this point of the stream. Products before the "gems" entry
     * simply keep their original value. */
    out = std::move(best);
    return !out.empty();
}

std::vector<std::uint8_t> make_price_bytes(std::int64_t price) {
    std::vector<std::uint8_t> out;
    out.push_back(0x24);
    put_varint(out, static_cast<std::uint64_t>(price));
    return out;
}

bool parse_catalog_file(const std::filesystem::path &path, RuleMap &rules, std::size_t &invalid_lines) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    rules.clear();
    invalid_lines = 0;
    std::string line;
    while (std::getline(in, line)) {
        std::string text = trim(line);
        if (text.empty() || text[0] == ';' || text[0] == '#') continue;
        if (text.front() == '[' && text.back() == ']') continue;
        std::string value_part = text;
        std::string meta_part;
        const std::size_t semi = text.find(';');
        if (semi != std::string::npos) {
            value_part = trim(std::string_view(text).substr(0, semi));
            meta_part = text.substr(semi + 1);
        }
        const std::size_t eq = value_part.find('=');
        if (eq == std::string::npos) {
            ++invalid_lines;
            continue;
        }
        std::string key = trim(std::string_view(value_part).substr(0, eq));
        std::string value = trim(std::string_view(value_part).substr(eq + 1));
        if (key.empty() || value.empty() || value.find('+') != std::string::npos ||
            value.find(',') != std::string::npos) {
            ++invalid_lines;
            continue;
        }
        std::string normalized = value;
        for (char &c : normalized) {
            if (c == ':' || c == '\t') c = ' ';
        }
        std::vector<std::string> tokens;
        std::size_t begin = 0;
        while (begin < normalized.size()) {
            while (begin < normalized.size() && std::isspace(static_cast<unsigned char>(normalized[begin])))
                ++begin;
            if (begin >= normalized.size()) break;
            std::size_t end = begin;
            while (end < normalized.size() && !std::isspace(static_cast<unsigned char>(normalized[end])))
                ++end;
            tokens.push_back(normalized.substr(begin, end - begin));
            begin = end;
        }
        if (tokens.size() != 2) {
            ++invalid_lines;
            continue;
        }
        const std::string currency = lower(tokens[0]);
        if (!is_coins_or_gems(currency)) {
            ++invalid_lines;
            continue;
        }
        const std::string &price_text = tokens[1];
        if (price_text.empty()) {
            ++invalid_lines;
            continue;
        }
        bool valid_number = true;
        for (char c : price_text) {
            if (!std::isdigit(static_cast<unsigned char>(c))) {
                valid_number = false;
                break;
            }
        }
        if (!valid_number) {
            ++invalid_lines;
            continue;
        }
        const unsigned long long price = std::strtoull(price_text.c_str(), nullptr, 10);
        if (price == 0 || price > kMaxPrice) {
            ++invalid_lines;
            continue;
        }
        Rule rule;
        rule.currency = currency;
        rule.price = static_cast<std::int64_t>(price);
        bool meta_ok = true;
        std::size_t meta_begin = 0;
        while (meta_begin <= meta_part.size()) {
            const std::size_t meta_end = meta_part.find(';', meta_begin);
            const std::string segment = trim(std::string_view(meta_part).substr(
                meta_begin, meta_end == std::string::npos ? std::string::npos : meta_end - meta_begin));
            if (!segment.empty()) {
                const std::size_t meq = segment.find('=');
                if (meq == std::string::npos) {
                    meta_ok = false;
                    break;
                }
                const std::string meta_key = lower(trim(std::string_view(segment).substr(0, meq)));
                const std::string meta_value = trim(std::string_view(segment).substr(meq + 1));
                if (meta_key == "category") {
                    if (meta_value.empty()) {
                        meta_ok = false;
                        break;
                    }
                    for (char c : meta_value) {
                        if (static_cast<unsigned char>(c) < 0x20) {
                            meta_ok = false;
                            break;
                        }
                    }
                    rule.category = meta_value;
                } else if (meta_key == "availability") {
                    const std::string lowered = lower(meta_value);
                    if (!valid_availability(lowered)) {
                        meta_ok = false;
                        break;
                    }
                    rule.availability = lowered;
                } else if (meta_key == "type") {
                    const std::string lowered = lower(meta_value);
                    if (!valid_type(lowered)) {
                        meta_ok = false;
                        break;
                    }
                    rule.type = lowered;
                } else if (meta_key == "exchange") {
                    const std::string lowered = lower(meta_value);
                    if (!valid_exchange(lowered)) {
                        meta_ok = false;
                        break;
                    }
                    rule.exchange = lowered;
                } else {
                    meta_ok = false;
                    break;
                }
            }
            if (meta_end == std::string::npos) break;
            meta_begin = meta_end + 1;
        }
        if (!meta_ok) {
            ++invalid_lines;
            continue;
        }
        rules[key] = rule;
    }
    return true;
}

struct BalanceCounts {
    std::map<std::string, std::set<std::string>> currencies;
};

void add_balance_product(std::map<std::string, std::set<std::string>> &currencies,
                         const ProductData &product, const RuleMap &rules) {
    const std::string key = canonical_sku(product.skus);
    if (key.empty()) return;
    std::string matched_key;
    const Rule *matched_rule = nullptr;
    int distinct = 0;
    if (find_rule_for_product(product, rules, &matched_key, &matched_rule, &distinct)) {
        if (distinct == 1 && matched_rule != nullptr) currencies[key].insert(matched_rule->currency);
        return;
    }
    if (eligible_soft_product(product)) currencies[key].insert(product.currency);
}

void count_balance(const std::vector<EntryData> &entries, const RuleMap &rules,
                   std::int64_t now, int &all_coins, int &all_gems, int &active_coins,
                   int &active_gems) {
    static const std::set<std::string> kMainCategories = {
        "8 Hour Offers", "LevelUpOffers", "Daily Offers", "QATest", "Pinatas",
        "EGPinatas", "NewPlantPinatas", "Plants", "BlackFriday_Plant", "Coins",
        "Gems", "Tickets", "Upgrades", "Bundles", "Events", "POTW", "POTW_LTE",
        "SALE_LTE", "SEASONAL_LTE", "Sale", "BlackFriday"};
    std::map<std::string, std::set<std::string>> all;
    std::map<std::string, std::set<std::string>> active;
    for (const EntryData &entry : entries) {
        const bool always_on = entry.has_start && entry.has_end && entry.start == 0 && entry.end == 0;
        const bool entry_active = always_on ||
                                  (entry.has_start && entry.has_end && entry.start <= now &&
                                   now <= entry.end);
        for (const ProductData &product : entry.products) {
            add_balance_product(all, product, rules);
            if (entry_active) add_balance_product(active, product, rules);
        }
    }
    all_coins = all_gems = active_coins = active_gems = 0;
    for (const auto &kv : all) {
        if (kv.second.size() != 1) continue;
        if (*kv.second.begin() == "coins") ++all_coins;
        else if (*kv.second.begin() == "gems") ++all_gems;
    }
    for (const auto &kv : active) {
        if (kv.second.size() != 1) continue;
        if (*kv.second.begin() == "coins") ++active_coins;
        else if (*kv.second.begin() == "gems") ++active_gems;
    }
}

void log_balance(const std::vector<EntryData> &entries, const RuleMap &rules) {
    int all_coins = 0, all_gems = 0, active_coins = 0, active_gems = 0;
    count_balance(entries, rules, static_cast<std::int64_t>(std::time(nullptr)), all_coins,
                  all_gems, active_coins, active_gems);
    const int active_total = active_coins + active_gems;
    const double coin_pct = active_total > 0 ? 100.0 * active_coins / active_total : 0.0;
    const double gem_pct = active_total > 0 ? 100.0 * active_gems / active_total : 0.0;
    std::printf("pvz2: [store] catalog balance: active main-tab soft products coins=%d gems=%d "
                "(%.1f%% / %.1f%%); all soft products coins=%d gems=%d\n",
                active_coins, active_gems, coin_pct, gem_pct, all_coins, all_gems);
}

std::uint64_t fnv1a64(const std::string &text) {
    std::uint64_t hash = 1469598103934665603ull;
    for (unsigned char c : text) {
        hash ^= c;
        hash *= 1099511628211ull;
    }
    return hash;
}

std::string product_type_for_category(const ProductData &product, bool plant_unlock) {
    if (plant_unlock || product.category == "Plants") return "plant";
    if (product.category == "Pinatas") return "pinata";
    if (product.category == "Upgrades") return "upgrade";
    if (product.category == "Coins" || product.category == "QuickCoins") return "coin_pack";
    if (product.category == "Gems" || product.category == "QuickGems") return "gem_pack";
    if (product.category == "QuickSprouts") return "sprout";
    if (product.category == "QuickGauntlets" || product.category == "Tickets") return "gauntlet";
    if (product.category == "QuickFuel") return "fuel";
    if (product.category == "Tutorial" || product.category == "Tutorial50MB") return "tutorial";
    return "other";
}

bool split_price_suffix(const std::string &sku, std::string &base, char &kind,
                        std::int64_t &amount) {
    const std::size_t dot = sku.rfind('.');
    if (dot != std::string::npos && dot + 2 < sku.size()) {
        const char k =
            static_cast<char>(std::tolower(static_cast<unsigned char>(sku[dot + 1])));
        if (k == 't' || k == 'g' || k == 'c' || k == 'm') {
            bool digits = dot + 2 < sku.size();
            for (std::size_t i = dot + 2; digits && i < sku.size(); ++i) {
                if (!std::isdigit(static_cast<unsigned char>(sku[i]))) digits = false;
            }
            if (digits) {
                const long long value = std::strtoll(sku.c_str() + dot + 2, nullptr, 10);
                if (value > 0 && value <= 100000000LL) {
                    base = sku.substr(0, dot);
                    kind = k;
                    amount = static_cast<std::int64_t>(value);
                    return true;
                }
            }
        }
    }
    static const std::string kTypo = "nonconsumet";
    if (sku.size() > kTypo.size() &&
        sku.compare(sku.size() - kTypo.size(), kTypo.size(), kTypo) == 0) {
        const std::size_t begin = sku.size() - kTypo.size();
        bool digits = begin + kTypo.size() < sku.size();
        for (std::size_t i = begin + kTypo.size(); digits && i < sku.size(); ++i) {
            if (!std::isdigit(static_cast<unsigned char>(sku[i]))) digits = false;
        }
        if (digits) {
            const long long value = std::strtoll(sku.c_str() + begin + kTypo.size(), nullptr, 10);
            if (value > 0) {
                base = sku.substr(0, begin) + "nonconsume";
                kind = 't';
                amount = static_cast<std::int64_t>(value);
                return true;
            }
        }
    }
    return false;
}

std::int64_t number_after_marker(const std::string &text, const std::string &marker) {
    const std::size_t pos = text.find(marker);
    if (pos == std::string::npos) return 0;
    const std::size_t begin = pos + marker.size();
    std::size_t end = begin;
    while (end < text.size() && std::isdigit(static_cast<unsigned char>(text[end]))) ++end;
    if (end == begin) return 0;
    return std::strtoll(text.substr(begin, end - begin).c_str(), nullptr, 10);
}

std::int64_t tier_from_comment(const std::string &comment) {
    const std::size_t dollar = comment.find('$');
    if (dollar == std::string::npos) return 0;
    const std::size_t begin = dollar + 1;
    std::size_t end = begin;
    while (end < comment.size() && std::isdigit(static_cast<unsigned char>(comment[end]))) ++end;
    if (end == begin) return 0;
    return std::strtoll(comment.substr(begin, end - begin).c_str(), nullptr, 10);
}

std::int64_t tier_to_gems(std::int64_t tier) {
    switch (tier) {
        case 1: return 20;
        case 2: return 30;
        case 5: return 100;
        case 10: return 200;
        case 12: return 240;
        case 15: return 300;
        case 20: return 400;
        case 40: return 800;
        case 50: return 1000;
        case 100: return 2000;
        default: return tier > 0 ? tier * 20 : 100;
    }
}

std::string catalog_safe_text(const std::string &text) {
    std::string out = text;
    for (char &c : out) {
        if (c == ';' || c == '\n' || c == '\r') c = ' ';
    }
    return out;
}

struct DefaultProduct {
    std::string category;
    std::string type;
    std::string currency;
    std::int64_t price = 0;
    std::int64_t tier = 0;
    std::int64_t units = 0;
    bool keep = false;
    bool candidate = false;
    std::string exchange = "none";
};

bool generate_default_catalog(const std::filesystem::path &path, const std::vector<EntryData> &entries) {
    const std::int64_t now = static_cast<std::int64_t>(std::time(nullptr));
    std::map<std::string, DefaultProduct> items;
    std::set<std::string> conflicts;
    std::size_t mint_skipped = 0;
    for (const EntryData &entry : entries) {
        if (!entry_is_active(entry, now)) continue;
        for (const ProductData &product : entry.products) {
            const std::string key = canonical_sku(product.skus);
            if (key.empty() || key == "easquared_coin_store") continue;
            const bool soft = eligible_soft_product(product);
            const bool plant = is_plant_unlock_product(product);
            if (!soft && !plant && !convertible_real_money_category(product.category)) continue;
            DefaultProduct d;
            d.category = catalog_safe_text(product.category);
            d.type = product_type_for_category(product, plant);
            std::string base;
            char kind = 0;
            std::int64_t amount = 0;
            const bool has_suffix = split_price_suffix(key, base, kind, amount);
            d.tier = has_suffix && kind == 't' ? amount : 0;
            if (d.tier == 0) d.tier = tier_from_comment(product.comment);
            if (d.type == "coin_pack") d.units = number_after_marker(key, ".coins.");
            else if (d.type == "gem_pack") d.units = number_after_marker(key, ".gems.");
            else if (d.type == "sprout") d.units = number_after_marker(key, ".sprout.");
            if (soft) {
                d.currency = product.currency;
                d.price = product.cost;
                d.keep = true;
                if (d.type == "gem_pack" && d.currency == "coins") d.exchange = "coins_to_gems";
                else if (d.type == "coin_pack" && d.currency == "gems") d.exchange = "gems_to_coins";
            } else if (plant) {
                if (has_suffix && kind == 'g' && amount > 0) {
                    d.currency = "gems";
                    d.price = amount;
                    d.keep = true;
                } else if (has_suffix && kind == 'm') {
                    ++mint_skipped;
                    continue;
                } else {
                    d.candidate = true;
                }
            } else {
                if (has_suffix && kind == 'g' && amount > 0) {
                    d.currency = "gems";
                    d.price = amount;
                    d.keep = true;
                } else if (has_suffix && kind == 'c' && amount > 0) {
                    d.currency = "coins";
                    d.price = amount;
                    d.keep = true;
                } else if (has_suffix && kind == 'm') {
                    ++mint_skipped;
                    continue;
                } else {
                    d.candidate = true;
                }
            }
            auto it = items.find(key);
            if (it == items.end()) {
                items.emplace(key, d);
                continue;
            }
            DefaultProduct &existing = it->second;
            if (existing.keep && d.keep) {
                if (existing.currency != d.currency || existing.price != d.price) conflicts.insert(key);
            } else if (existing.candidate && d.candidate) {
                if (existing.tier == 0 && d.tier > 0) existing.tier = d.tier;
                if (existing.units == 0 && d.units > 0) existing.units = d.units;
            } else {
                conflicts.insert(key);
            }
        }
    }
    for (const std::string &key : conflicts) items.erase(key);

    std::vector<std::string> candidates;
    for (const auto &kv : items) {
        if (kv.second.candidate) candidates.push_back(kv.first);
    }
    std::sort(candidates.begin(), candidates.end());
    std::size_t alternate = 0;
    for (const std::string &key : candidates) {
        DefaultProduct &d = items[key];
        if (d.type == "coin_pack") {
            std::int64_t gems_price = 40;
            if (d.tier >= 100) gems_price = 800;
            else if (d.tier >= 50) gems_price = 400;
            else if (d.tier >= 20) gems_price = 160;
            else if (d.tier >= 10) gems_price = 80;
            else if (d.tier >= 5) gems_price = 40;
            else if (d.tier >= 2) gems_price = 20;
            d.currency = "gems";
            d.price = gems_price;
            d.exchange = "gems_to_coins";
        } else if (d.type == "gem_pack") {
            const std::int64_t gems_amount = d.units > 0 ? d.units : 50;
            d.currency = "coins";
            d.price = gems_amount * 100;
            d.exchange = "coins_to_gems";
        } else {
            d.currency = (alternate % 2 == 0) ? "coins" : "gems";
            ++alternate;
            std::int64_t gems_value = tier_to_gems(d.tier > 0 ? d.tier : 5);
            if (d.type == "plant") {
                static const int multipliers[] = {100, 110, 120, 130, 150};
                gems_value = gems_value * multipliers[fnv1a64(key) % 5] / 100;
            } else if (d.type == "pinata") {
                gems_value = gems_value * 120 / 100;
            } else if (d.type == "sprout") {
                const std::int64_t units = d.units > 0 ? d.units : 5;
                gems_value = 20 + units * 3;
            }
            if (d.currency == "coins") gems_value *= 100;
            if (gems_value <= 0) gems_value = 100;
            if (gems_value > static_cast<std::int64_t>(kMaxPrice)) {
                gems_value = static_cast<std::int64_t>(kMaxPrice);
            }
            d.price = gems_value;
        }
        d.keep = false;
    }

    int coins = 0, gems = 0, kept = 0, converted = 0, converted_coins = 0, converted_gems = 0;
    int exchanges_coins_to_gems = 0, exchanges_gems_to_coins = 0;
    for (const auto &kv : items) {
        const DefaultProduct &d = kv.second;
        if (d.currency == "coins") ++coins;
        else if (d.currency == "gems") ++gems;
        if (d.keep) {
            ++kept;
        } else {
            ++converted;
            if (d.currency == "coins") ++converted_coins;
            else if (d.currency == "gems") ++converted_gems;
        }
        if (d.exchange == "coins_to_gems") ++exchanges_coins_to_gems;
        else if (d.exchange == "gems_to_coins") ++exchanges_gems_to_coins;
    }

    std::error_code ec;
    if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path(), ec);
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) {
            std::printf("pvz2: [store] cannot create default catalog '%s'\n", path.string().c_str());
            return false;
        }
        out << "; PvZ 2 PC Native - original store local catalog (v2)\n"
            << "; catalog-version=2\n"
            << "; Generated from the read-only OBB MARKET_SCHEDULE.RTON active schedule entries.\n"
            << "; Format: <market_id> = <coins|gems> <price> [; category=<name>; availability=<active|always|seasonal|legacy|disabled>; type=<type>; exchange=<none|coins_to_gems|gems_to_coins>]\n"
            << "; Each product uses exactly one currency. Original coin/gem products keep\n"
            << "; their exact price. Active real-money products get one local virtual price;\n"
            << "; the default conversion is balanced between coins and gems and varies by\n"
            << "; original tier and product type. Mint-priced seasonal products (" << mint_skipped
            << " keys) keep their original mint price and are not listed here.\n"
            << "; Catalog: " << items.size() << " products (" << coins << " coins / " << gems
            << " gems); kept native=" << kept << "; converted=" << converted << " ("
            << converted_coins << " coins / " << converted_gems << " gems); exchanges coins_to_gems="
            << exchanges_coins_to_gems << " gems_to_coins=" << exchanges_gems_to_coins
            << "; conflicts=" << conflicts.size() << ".\n\n";
        for (const auto &kv : items) {
            const DefaultProduct &d = kv.second;
            out << kv.first << " = " << d.currency << ' ' << d.price
                << " ; category=" << (d.category.empty() ? "unknown" : d.category)
                << "; availability=active; type=" << d.type << "; exchange=" << d.exchange
                << '\n';
        }
        if (!out.good()) {
            out.close();
            std::filesystem::remove(temp, ec);
            std::printf("pvz2: [store] failed writing default catalog '%s'\n", path.string().c_str());
            return false;
        }
    }
    std::filesystem::rename(temp, path, ec);
    if (ec) {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        std::filesystem::rename(temp, path, ignored);
        ec.clear();
    }
    if (ec || !std::filesystem::is_regular_file(path, ec)) {
        std::printf("pvz2: [store] cannot install default catalog '%s'\n", path.string().c_str());
        return false;
    }
    std::printf("pvz2: [store] generated default catalog '%s' (%zu products: %d coins / %d gems; "
                "kept=%d; converted=%d [%d coins / %d gems]; exchanges coins_to_gems=%d "
                "gems_to_coins=%d; mint-priced skipped=%zu; conflicts=%zu)\n",
                path.string().c_str(), items.size(), coins, gems, kept, converted, converted_coins,
                converted_gems, exchanges_coins_to_gems, exchanges_gems_to_coins, mint_skipped,
                conflicts.size());
    return true;
}

struct Replacement {
    std::size_t begin = 0;
    std::size_t end = 0;
    std::vector<std::uint8_t> bytes;
};

/* 8.8.1 derives the soft price and currency of native store products from the
 * SKU suffix (.g100 = 100 gems, .c5000 = 5000 coins, .m100 = mints,
 * .t5 = real-money tier). A converted product keeps its original delivery when
 * the suffix is rewritten to .g<price> or .c<price>. */
std::string sku_for_rule(const std::string &sku, const std::string &currency, std::int64_t price) {
    const char code = currency == "coins" ? 'c' : 'g';
    const std::string suffix = std::string(".") + code + std::to_string(static_cast<long long>(price));
    std::string base;
    char kind = 0;
    std::int64_t amount = 0;
    if (split_price_suffix(sku, base, kind, amount)) return base + suffix;
    static const std::string kNonconsume = ".nonconsume";
    const std::size_t np = sku.rfind(kNonconsume);
    if (np != std::string::npos) {
        const std::size_t end = np + kNonconsume.size();
        if (end == sku.size()) return sku + suffix;
        return std::string();
    }
    static const std::string kConsume = ".consume";
    const std::size_t cp = sku.rfind(kConsume);
    if (cp != std::string::npos) {
        const std::size_t end = cp + kConsume.size();
        if (end == sku.size()) return sku + suffix;
        if (sku.compare(end, 9, ".tutorial") == 0) return sku.substr(0, end) + suffix;
    }
    return std::string();
}

bool sku_matches_rule_price(const std::vector<std::string> &skus, const std::string &currency,
                            std::int64_t price) {
    const std::string key = canonical_sku(skus);
    std::string base;
    char kind = 0;
    std::int64_t amount = 0;
    if (!split_price_suffix(key, base, kind, amount)) return false;
    if (currency == "gems" && kind == 'g' && amount == price) return true;
    if (currency == "coins" && kind == 'c' && amount == price) return true;
    return false;
}

bool apply_catalog(const std::vector<EntryData> &entries, const RuleMap &rules,
                   const std::vector<std::string> &s90, const std::vector<std::string> &s92,
                   std::vector<Replacement> &replacements, bool log_details) {
    replacements.clear();
    std::set<std::string> seen_keys;
    std::set<std::string> refused_premium_keys;
    std::set<std::string> conflict_keys;
    std::set<std::string> growth_skipped_keys;
    std::size_t applied_occurrences = 0;
    std::size_t changed_occurrences = 0;
    std::size_t conflict_occurrences = 0;
    std::size_t premium_occurrences = 0;
    std::size_t table_guard_skips = 0;
    std::size_t kept_occurrences = 0;
    std::map<std::string, std::string> converted_currencies;

    struct CommentDonor {
        std::size_t begin = 0;
        std::size_t end = 0;
        std::string text;
        bool used = false;
    };
    std::vector<CommentDonor> donors;
    for (const EntryData &entry : entries) {
        for (const ProductData &product : entry.products) {
            if (is_plant_unlock_product(product) || is_gem_exchange_product(product)) continue;
            if (!product.has_comment || product.comment_tag != 0x90 || product.comment.empty()) continue;
            if (find_rule_for_product(product, rules, nullptr, nullptr, nullptr)) continue;
            donors.push_back(CommentDonor{product.comment_begin, product.comment_end, product.comment, false});
        }
    }
    std::sort(donors.begin(), donors.end(), [](const CommentDonor &a, const CommentDonor &b) {
        return a.text.size() > b.text.size();
    });

    const std::int64_t now = static_cast<std::int64_t>(std::time(nullptr));
    for (const EntryData &entry : entries) {
        /* M0.8.65: rules only touch live store entries (always-on or in date).
         * Historical seasonal entries keep their original schedule bytes. */
        if (!entry_is_active(entry, now)) continue;
        for (const ProductData &product : entry.products) {
            std::string matched_key;
            const Rule *rule = nullptr;
            int distinct = 0;
            bool matched = find_rule_for_product(product, rules, &matched_key, &rule, &distinct);
            const bool gem_exchange = is_gem_exchange_product(product);
            Rule exchange_rule;
            if (!matched && gem_exchange && default_gem_exchange_rule(product, exchange_rule)) {
                matched = true;
                matched_key = canonical_sku(product.skus);
                rule = &exchange_rule;
                distinct = 1;
            }
            if (!matched) continue;
            seen_keys.insert(matched_key);
            const bool plant_unlock = is_plant_unlock_product(product);
            const bool soft_product = eligible_soft_product(product);
            const bool convertible_category = convertible_real_money_category(product.category);
            if (!soft_product && !gem_exchange && !plant_unlock && !convertible_category) {
                ++premium_occurrences;
                refused_premium_keys.insert(matched_key);
                continue;
            }
            if (distinct > 1 || rule == nullptr) {
                ++conflict_occurrences;
                conflict_keys.insert(matched_key);
                continue;
            }
            const std::string effective_type = (rule->type.empty() || rule->type == "other")
                ? product_type_for_category(product, plant_unlock) : rule->type;
            if (gem_exchange && rule->currency != "coins") {
                ++conflict_occurrences;
                conflict_keys.insert(matched_key);
                continue;
            }
            if (effective_type == "gem_pack" && rule->currency != "coins") {
                ++conflict_occurrences;
                conflict_keys.insert(matched_key);
                continue;
            }
            if (effective_type == "coin_pack" && rule->currency != "gems") {
                ++conflict_occurrences;
                conflict_keys.insert(matched_key);
                continue;
            }
            if (rule->exchange != "none" && !rule->exchange.empty()) {
                const bool valid_exchange_pair =
                    (effective_type == "coin_pack" && rule->exchange == "gems_to_coins" &&
                     rule->currency == "gems") ||
                    (effective_type == "gem_pack" && rule->exchange == "coins_to_gems" &&
                     rule->currency == "coins");
                if (!valid_exchange_pair) {
                    ++conflict_occurrences;
                    conflict_keys.insert(matched_key);
                    continue;
                }
            }
            ++applied_occurrences;
            const bool currency_changes = rule->currency != product.currency;
            const bool price_changes = rule->price != product.cost;
            const bool sku_already_matches =
                sku_matches_rule_price(product.skus, rule->currency, rule->price);
            std::string native_base;
            char native_kind = 0;
            std::int64_t native_amount = 0;
            const bool has_native_suffix = split_price_suffix(
                canonical_sku(product.skus), native_base, native_kind, native_amount);
            const bool native_suffix_priced = has_native_suffix &&
                (native_kind == 'g' || native_kind == 'c');
            /* Native suffix-priced products already sell for exactly their
             * original coin/gem price; leave every byte untouched. */
            if (sku_already_matches && product.currency.empty() && product.cost < 0) {
                ++kept_occurrences;
                continue;
            }
            const bool premium_converted = !soft_product;
            const bool real_money_conversion = !soft_product && !native_suffix_priced;
            std::vector<Replacement> sku_replacements;
            std::int64_t sku_growth = 0;
            for (const SkuToken &token : product.sku_tokens) {
                if (token.tag != 0x90) continue;
                const std::string rewritten = sku_for_rule(token.text, rule->currency, rule->price);
                if (rewritten.empty() || rewritten == token.text) continue;
                std::vector<std::uint8_t> bytes = make_text_value(rewritten, 0x90);
                sku_growth += static_cast<std::int64_t>(bytes.size()) -
                              static_cast<std::int64_t>(token.end - token.begin);
                sku_replacements.push_back(
                    Replacement{token.begin, token.end, std::move(bytes)});
            }
            if (!currency_changes && !price_changes && sku_replacements.empty()) {
                ++kept_occurrences;
                continue;
            }
            if (premium_converted && sku_replacements.empty() && !sku_already_matches) {
                ++conflict_occurrences;
                conflict_keys.insert(matched_key);
                continue;
            }
            std::vector<std::uint8_t> currency_bytes;
            bool apply_currency_change = currency_changes;
            if (currency_changes) {
                if (!make_currency_bytes(rule->currency, s90, product.currency_s90_limit, s92,
                                         product.currency_s92_limit, currency_bytes)) {
                    if (rule->currency == "coins" && product.currency.empty()) {
                        /* The RTON string table has no "coins" entry yet at this
                         * stream position. Keep SoftCurrency empty and let the
                         * SKU suffix (.c<price>) and SoftCost carry the local
                         * coin price. */
                        apply_currency_change = false;
                    } else {
                        ++table_guard_skips;
                        std::printf("pvz2: [store] catalog: currency change skipped for '%s' "
                                    "(no shared-string reference available)\n",
                                    matched_key.c_str());
                        continue;
                    }
                }
            }
            /* A 0x90 token appends to the shared string table. Replacing it
             * with a reference would shift later table references. */
            if (apply_currency_change && product.currency_tag == 0x90) {
                ++table_guard_skips;
                std::printf("pvz2: [store] catalog: currency change skipped for '%s' "
                            "(SoftCurrency is an RTON string append token)\n",
                            matched_key.c_str());
                continue;
            }
            std::vector<std::uint8_t> cost_bytes;
            if (price_changes) cost_bytes = make_price_bytes(rule->price);

            std::int64_t growth = sku_growth;
            if (apply_currency_change) {
                growth += static_cast<std::int64_t>(currency_bytes.size()) -
                          static_cast<std::int64_t>(product.currency_end - product.currency_begin);
            }
            if (price_changes) {
                growth += static_cast<std::int64_t>(cost_bytes.size()) -
                          static_cast<std::int64_t>(product.cost_end - product.cost_begin);
            }

            std::vector<std::uint8_t> comment_bytes;
            std::vector<Replacement> donor_replacements;
            if (growth > 0) {
                const std::size_t old_token = product.comment_end - product.comment_begin;
                bool fits = false;
                if (product.has_comment && !product.comment.empty()) {
                    for (std::size_t keep = product.comment.size(); ; --keep) {
                        std::vector<std::uint8_t> candidate =
                            make_text_value(product.comment.substr(0, keep), product.comment_tag);
                        if (candidate.size() + static_cast<std::size_t>(growth) <= old_token) {
                            comment_bytes = std::move(candidate);
                            fits = true;
                            break;
                        }
                        if (keep == 0) break;
                    }
                }
                if (!fits) {
                    /* The product's own developer Comment is too short. Borrow
                     * the missing bytes from the unused Comment of another
                     * (non-plant, unruled) product: shortening keeps every
                     * shared-table entry in place. */
                    std::int64_t saved = 0;
                    if (product.has_comment && !product.comment.empty()) {
                        comment_bytes = make_text_value("", product.comment_tag);
                        saved = static_cast<std::int64_t>(old_token) -
                                static_cast<std::int64_t>(comment_bytes.size());
                    }
                    std::int64_t need = growth - saved;
                    for (CommentDonor &donor : donors) {
                        if (need <= 0) break;
                        if (donor.used) continue;
                        const std::size_t old_donor_token = donor.end - donor.begin;
                        std::size_t save_here = static_cast<std::size_t>(need);
                        if (save_here > donor.text.size()) save_here = donor.text.size();
                        std::vector<std::uint8_t> shorter = make_text_value(
                            donor.text.substr(0, donor.text.size() - save_here), 0x90);
                        const std::int64_t real_save = static_cast<std::int64_t>(old_donor_token) -
                                                      static_cast<std::int64_t>(shorter.size());
                        if (real_save <= 0) continue;
                        donor.used = true;
                        donor_replacements.push_back(
                            Replacement{donor.begin, donor.end, std::move(shorter)});
                        need -= real_save;
                    }
                    if (need <= 0) fits = true;
                }
                if (!fits) {
                    growth_skipped_keys.insert(matched_key);
                    continue;
                }
            }

            for (Replacement &replacement : donor_replacements) {
                replacements.push_back(std::move(replacement));
            }
            for (Replacement &replacement : sku_replacements) {
                replacements.push_back(std::move(replacement));
            }
            if (apply_currency_change) {
                replacements.push_back(Replacement{product.currency_begin, product.currency_end,
                                                   std::move(currency_bytes)});
            }
            if (price_changes) {
                replacements.push_back(Replacement{product.cost_begin, product.cost_end,
                                                   std::move(cost_bytes)});
            }
            std::vector<std::uint8_t> max_purchase_bytes;
            if (premium_converted && product.has_max_purchase && product.max_purchase < 0) {
                max_purchase_bytes = {0x24, 0x00};
                replacements.push_back(Replacement{product.max_purchase_begin,
                                                   product.max_purchase_end,
                                                   std::move(max_purchase_bytes)});
            }
            if (!comment_bytes.empty()) {
                replacements.push_back(Replacement{product.comment_begin, product.comment_end,
                                                   std::move(comment_bytes)});
            }
            if (real_money_conversion) converted_currencies[matched_key] = rule->currency;
            ++changed_occurrences;
        }
    }

    std::set<std::string> unknown_keys;
    for (const auto &kv : rules) {
        if (seen_keys.count(kv.first) == 0) unknown_keys.insert(kv.first);
    }
    if (log_details) {
        std::size_t converted_coins = 0, converted_gems = 0;
        for (const auto &kv : converted_currencies) {
            if (kv.second == "coins") ++converted_coins;
            else if (kv.second == "gems") ++converted_gems;
        }
        const double converted_total = static_cast<double>(converted_coins + converted_gems);
        std::printf("pvz2: [store] catalog: rules=%zu applied=%zu changed=%zu kept=%zu "
                    "premium_refused=%zu conflicts=%zu table_guard=%zu growth_skipped=%zu "
                    "unknown=%zu\n",
                    rules.size(), applied_occurrences, changed_occurrences, kept_occurrences,
                    refused_premium_keys.size(), conflict_keys.size(), table_guard_skips,
                    growth_skipped_keys.size(), unknown_keys.size());
        if (premium_occurrences > 0) {
            std::printf("pvz2: [store] catalog: original premium/real-money products were left "
                        "locked (%zu occurrence(s), %zu key(s))\n",
                        premium_occurrences, refused_premium_keys.size());
        }
        if (!converted_currencies.empty()) {
            std::printf("pvz2: [store] catalog: %zu real-money key(s) converted to local "
                        "currency (coins=%zu gems=%zu; %.1f%% / %.1f%%)\n",
                        converted_currencies.size(), converted_coins, converted_gems,
                        converted_total > 0 ? 100.0 * converted_coins / converted_total : 0.0,
                        converted_total > 0 ? 100.0 * converted_gems / converted_total : 0.0);
        }
        if (kept_occurrences > 0) {
            std::printf("pvz2: [store] catalog: %zu product occurrence(s) already priced in "
                        "coins/gems kept unchanged\n", kept_occurrences);
        }
        if (table_guard_skips > 0) {
            std::printf("pvz2: [store] catalog: %zu change(s) skipped to preserve the RTON "
                        "shared string table\n",
                        table_guard_skips);
        }
        for (const std::string &key : growth_skipped_keys) {
            std::printf("pvz2: [store] catalog: override for '%s' skipped because it does not fit "
                        "the original MARKET_SCHEDULE.RTON size\n",
                        key.c_str());
        }
        std::fflush(stdout);
    }
    return !replacements.empty();
}

bool catalog_has_version(const std::filesystem::path &path, int version) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    char buffer[4096];
    in.read(buffer, sizeof(buffer));
    const std::streamsize count = in.gcount();
    if (count <= 0) return false;
    const std::string marker = "; catalog-version=" + std::to_string(version);
    return std::search(buffer, buffer + count, marker.begin(), marker.end()) != buffer + count;
}

bool patch_schedule_bytes(const std::uint8_t *data, std::size_t size, std::size_t *patched_size,
                          bool log_details) {
    /* The decompressed RSG starts with other files before MARKET_SCHEDULE.RTON;
     * find its root and hand the same buffer prefix to the parser. */
    const std::uint8_t *begin = data;
    const std::uint8_t *end = data + size;
    auto it = std::search(begin, end, reinterpret_cast<const std::uint8_t *>(kScheduleNeedle),
                          reinterpret_cast<const std::uint8_t *>(kScheduleNeedle) + kScheduleNeedleLen);
    if (it == end) return false;
    const std::size_t needle_pos = static_cast<std::size_t>(it - begin);
    const std::size_t search_from = needle_pos > 65536 ? needle_pos - 65536 : 0;
    std::size_t rton_start = static_cast<std::size_t>(-1);
    for (std::size_t i = needle_pos; i > search_from;) {
        --i;
        if (i + sizeof(kRtonMagic) <= size &&
            std::memcmp(begin + i, kRtonMagic, sizeof(kRtonMagic)) == 0) {
            rton_start = i;
            break;
        }
    }
    if (rton_start == static_cast<std::size_t>(-1)) {
        if (log_details) {
            std::printf("pvz2: [store] MarketScheduleEntries found without an RTON header\n");
        }
        return false;
    }

    ScheduleParser parser(begin + rton_start, size - rton_start);
    if (!parser.parse() || !parser.ok()) return false;
    const std::size_t original_len = parser.end_offset();
    if (original_len < 8 || rton_start + original_len > size) {
        if (log_details) {
            std::printf("pvz2: [store] MARKET_SCHEDULE RTON has an invalid length\n");
        }
        return false;
    }
    const std::size_t slot_len = (original_len + 0xFFFu) & ~static_cast<std::size_t>(0xFFFu);
    if (rton_start + slot_len > size) {
        if (log_details) {
            std::printf("pvz2: [store] MARKET_SCHEDULE RTON slot exceeds the decompressed group\n");
        }
        return false;
    }

    /* M0.8.65: read-only audit of the original schedule before any catalog rule
     * is applied. PVZ2_STORE_AUDIT=1 prints every product occurrence;
     * PVZ2_STORE_DUMP_RTON=<path> saves the unmodified RTON for offline study. */
    const char *audit_env = std::getenv("PVZ2_STORE_AUDIT");
    if (audit_env != nullptr && std::strcmp(audit_env, "1") == 0) {
        for (const EntryData &entry : parser.entries()) {
            for (const ProductData &product : entry.products) {
                std::string skus;
                for (const std::string &sku : product.skus) {
                    if (!skus.empty()) skus.push_back('|');
                    skus += sku;
                }
                std::printf("pvz2: [store-audit] start=%lld end=%lld category=%s currency=%s cost=%lld "
                            "max=%lld skus=%s\n",
                            static_cast<long long>(entry.start), static_cast<long long>(entry.end),
                            product.category.c_str(), product.currency.c_str(),
                            static_cast<long long>(product.cost),
                            static_cast<long long>(product.max_purchase), skus.c_str());
            }
        }
        std::fflush(stdout);
    }
    const char *dump_env = std::getenv("PVZ2_STORE_DUMP_RTON");
    if (dump_env != nullptr && dump_env[0] != '\0') {
        if (FILE *dump_file = std::fopen(dump_env, "wb")) {
            const std::size_t written =
                std::fwrite(begin + rton_start, 1, original_len, dump_file);
            std::fclose(dump_file);
            std::printf("pvz2: [store] original MARKET_SCHEDULE.RTON saved to '%s' (%zu/%zu bytes)\n",
                        dump_env, written, original_len);
            std::fflush(stdout);
        }
    }

    std::string configured = pvz2_config()->store_catalog_path;
    std::filesystem::path catalog_path;
    if (!configured.empty()) {
        catalog_path = std::filesystem::u8path(configured);
    } else {
        const std::string userdata = pvz2_config()->userdata_dir;
        if (userdata.empty()) return false;
        catalog_path = std::filesystem::u8path(userdata) / "store_catalog.ini";
    }
    std::error_code ec;
    bool exists = std::filesystem::is_regular_file(catalog_path, ec) && !ec;
    if (exists && !catalog_has_version(catalog_path, 2)) {
        /* Legacy v1 catalogs priced every plant at 100 gems and did not keep
         * native prices consistently. Back up the old file once and generate
         * the corrected v2 default catalog. */
        std::filesystem::path backup = catalog_path;
        backup += ".pre-v2.bak";
        std::error_code copy_ec;
        if (!std::filesystem::exists(backup, copy_ec)) {
            std::filesystem::copy_file(catalog_path, backup, copy_ec);
        }
        const bool migrated = generate_default_catalog(catalog_path, parser.entries());
        if (log_details) {
            std::printf("pvz2: [store] legacy catalog migrated to v2: %s (backup: %s)\n",
                        migrated ? "OK" : "FAILED", backup.string().c_str());
        }
        if (!migrated) {
            std::error_code restore_ec;
            std::filesystem::copy_file(backup, catalog_path,
                                       std::filesystem::copy_options::overwrite_existing,
                                       restore_ec);
        }
    }

    RuleMap rules;
    std::size_t invalid_lines = 0;
    if (!exists) {
        if (!generate_default_catalog(catalog_path, parser.entries())) return false;
        exists = std::filesystem::is_regular_file(catalog_path, ec) && !ec;
    }
    if (exists) {
        if (!parse_catalog_file(catalog_path, rules, invalid_lines)) {
            if (log_details) {
                std::printf("pvz2: [store] cannot read catalog '%s'\n",
                            catalog_path.string().c_str());
            }
            pvz2_event_log_printf("STORE", "catalog_read", "path=\"%s\" result=FAIL",
                                  catalog_path.string().c_str());
            return false;
        }
        if (log_details) {
            pvz2_event_log_printf("STORE", "catalog_read",
                                  "path=\"%s\" rules=%zu invalid_lines=%zu result=OK",
                                  catalog_path.string().c_str(), rules.size(), invalid_lines);
        }
    }

    std::vector<Replacement> replacements;
    const bool has_changes = apply_catalog(parser.entries(), rules, parser.strings90(),
                                           parser.strings92(), replacements, log_details);
    if (log_details && invalid_lines > 0) {
        std::printf("pvz2: [store] catalog '%s': %zu invalid line(s) ignored\n",
                    catalog_path.string().c_str(), invalid_lines);
    }
    if (log_details) log_balance(parser.entries(), rules);

    if (!has_changes || replacements.empty()) {
        if (log_details) {
            std::printf("pvz2: [store] catalog active; original MARKET_SCHEDULE.RTON kept "
                        "unchanged\n");
        }
        return false;
    }

    std::sort(replacements.begin(), replacements.end(),
              [](const Replacement &a, const Replacement &b) { return a.begin < b.begin; });
    std::vector<std::uint8_t> output;
    output.reserve(original_len + 256);
    std::size_t cursor = 0;
    for (const Replacement &replacement : replacements) {
        if (replacement.begin < cursor || replacement.end > original_len ||
            replacement.begin > replacement.end || replacement.end < replacement.begin) {
            if (log_details) {
                std::printf("pvz2: [store] catalog replacement ranges are inconsistent; ignored\n");
            }
            return false;
        }
        const std::uint8_t *source = begin + rton_start;
        if (replacement.bytes.size() == replacement.end - replacement.begin &&
            std::memcmp(source + replacement.begin, replacement.bytes.data(),
                        replacement.bytes.size()) == 0) {
            cursor = replacement.end;
            continue;
        }
        output.insert(output.end(), source + cursor, source + replacement.begin);
        output.insert(output.end(), replacement.bytes.begin(), replacement.bytes.end());
        cursor = replacement.end;
    }
    const std::uint8_t *source = begin + rton_start;
    output.insert(output.end(), source + cursor, source + original_len);

    if (output.size() > original_len) {
        if (log_details) {
            std::printf("pvz2: [store] catalog override needs %zu bytes but the engine reads the "
                        "original %zu-byte MARKET_SCHEDULE.RTON; no changes applied\n",
                        output.size(), original_len);
        }
        return false;
    }
    if (output.size() == original_len &&
        std::memcmp(source, output.data(), original_len) == 0) {
        if (log_details) {
            std::printf("pvz2: [store] catalog active; no byte-level RTON change needed\n");
        }
        return false;
    }

    std::uint8_t *target = const_cast<std::uint8_t *>(begin + rton_start);
    std::memcpy(target, output.data(), output.size());
    if (output.size() < slot_len) {
        std::memset(target + output.size(), 0, slot_len - output.size());
    }
    *patched_size = output.size();
    std::printf("pvz2: [store] patched MARKET_SCHEDULE.RTON in memory: %zu -> %zu bytes (slot %zu)\n",
                original_len, output.size(), slot_len);
    pvz2_event_log_printf("STORE", "market_patched",
                          "original_bytes=%zu patched_bytes=%zu slot=%zu replacements=%zu result=OK",
                          original_len, output.size(), slot_len, replacements.size());
    std::fflush(stdout);
    return true;
}

}  // namespace

bool maybe_patch_market_schedule(std::uint8_t *buffer, std::size_t size) {
    if (buffer == nullptr || size < kMinScheduleBuffer) return false;
    std::lock_guard<std::mutex> lock(g_store_mutex);
    std::size_t patched_size = 0;
    const bool patched = patch_schedule_bytes(buffer, size, &patched_size, true);
    pvz2_event_log_printf("STORE", "market_schedule",
                          "group_bytes=%zu patched=%d patched_bytes=%zu", size, patched ? 1 : 0,
                          patched_size);
    return patched;
}

bool maybe_patch_market_schedule_in_memory(std::uint8_t *memory, std::size_t size) {
    if (memory == nullptr || size < kMinScheduleBuffer) return false;
    std::lock_guard<std::mutex> lock(g_store_mutex);
    const std::uint8_t *needle_begin = reinterpret_cast<const std::uint8_t *>(kScheduleNeedle);
    const std::uint8_t *needle_end = needle_begin + kScheduleNeedleLen;
    const std::boyer_moore_horspool_searcher searcher(needle_begin, needle_end);
    std::size_t cursor = 0;
    bool patched_any = false;
    bool logged_copy = false;
    while (cursor + kScheduleNeedleLen <= size) {
        auto hit = std::search(memory + cursor, memory + size, searcher);
        if (hit == memory + size) break;
        const std::size_t needle_pos = static_cast<std::size_t>(hit - memory);
        const std::size_t search_from = needle_pos > 65536 ? needle_pos - 65536 : 0;
        std::size_t rton_start = static_cast<std::size_t>(-1);
        for (std::size_t i = needle_pos; i > search_from;) {
            --i;
            if (i + sizeof(kRtonMagic) <= size &&
                std::memcmp(memory + i, kRtonMagic, sizeof(kRtonMagic)) == 0) {
                rton_start = i;
                break;
            }
        }
        if (rton_start != static_cast<std::size_t>(-1)) {
            std::size_t patched_size = 0;
            const bool patched = patch_schedule_bytes(memory + rton_start, size - rton_start,
                                                      &patched_size, !logged_copy);
            if (patched) {
                patched_any = true;
            }
            logged_copy = true;
        }
        cursor = needle_pos + 1;
    }
    if (patched_any || logged_copy) {
        pvz2_event_log_printf("STORE", "market_schedule_memory", "bytes=%zu patched=%d", size,
                              patched_any ? 1 : 0);
    }
    return patched_any;
}

}  // namespace pvz2native::store_catalog
