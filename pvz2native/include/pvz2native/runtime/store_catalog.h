/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_STORE_CATALOG_H
#define PVZ2NATIVE_RUNTIME_STORE_CATALOG_H

#include <cstddef>
#include <cstdint>

namespace pvz2native::store_catalog {

/* Applies the profile's local store catalog to the original MARKET_SCHEDULE
 * RTON after the engine decompresses its RSG package group, but before the
 * engine parses it.
 *
 * The catalog is read from [store] catalog (or from <userdata>/store_catalog.ini
 * when the key is empty). If the catalog file is missing, a default v2 catalog
 * is generated there from the live schedule entries. Each line assigns one
 * currency (coins or gems) and one price to a product market ID and may carry
 * metadata: category, availability, type and exchange rule. Old v1 catalogs
 * are backed up as store_catalog.ini.pre-v2.bak and regenerated once.
 *
 * Native prices are preserved: products whose SKU suffix already encodes a
 * coin/gem price (.g100 = 100 gems, .c5000 = 5000 coins, .g20 = 20 gems) keep
 * their exact price. Mint-priced seasonal products (.m100/.m25) are left
 * untouched. Active real-money products (Plants, Upgrades, Pinatas, coin and
 * gem packs, sprouts) get one local virtual price (about 50/50 coins/gems by
 * default). Conversions rewrite SoftCurrency/SoftCost/MaxPurchase and the SKU
 * suffix (.g<price> or .c<price>) so the original store shows that price and
 * delivers the product through its own flow. Coin packs cost gems and gem
 * packs cost coins; no product uses two currencies.
 *
 * Only live schedule entries (always-on or in date) are touched; historical
 * seasonal offers keep their original bytes. Unsupported/legacy categories
 * remain refused even if the catalog names them. When no byte actually
 * changes, the original RTON is left untouched.
 *
 * Returns true when the RTON bytes were rewritten in place. `buffer`/`size`
 * are a decompressed RSG buffer in guest memory. */
bool maybe_patch_market_schedule(std::uint8_t *buffer, std::size_t size);

/* Same as maybe_patch_market_schedule(), for a large RSG group that the engine
 * inflates in chunks into a separate buffer. Scans guest memory for valid
 * MarketSchedule RTON copies and patches every copy in place. */
bool maybe_patch_market_schedule_in_memory(std::uint8_t *memory, std::size_t size);

}  // namespace pvz2native::store_catalog

#endif
