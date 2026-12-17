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
 * when the key is empty). If the catalog file is missing, a default catalog
 * with the original coin/gem products is generated there. The file assigns one
 * currency (coins or gems) and one price to each product market ID.
 *
 * Only products whose original schedule entry already uses coins or gems are
 * eligible. Premium / real-money entries (SoftCurrency != coins|gems or no
 * positive soft cost) are never changed, even if the catalog names them.
 * When no byte actually changes, the original RTON is left untouched.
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
