/* SPDX-License-Identifier: MIT */
#ifndef PVZ2NATIVE_RUNTIME_RESOURCE_OVERLAY_H
#define PVZ2NATIVE_RUNTIME_RESOURCE_OVERLAY_H

#include <cstdint>
#include <string>

namespace pvz2native::resource_overlay {

/* Resolve one guest asset path beneath a configured overlay root.
 *
 * This is a read-only lookup: the root and target must exist, the target must
 * be a regular file, and canonicalization must keep it within the root. Paths
 * that are absolute, traverse parents, name Windows device/ADS paths, or point
 * into No_Backup are rejected. Returns false for a miss or invalid path. */
bool resolve(const std::string &root, const std::string &guest_path,
             std::string *host_path, std::uint64_t *size);

}  // namespace pvz2native::resource_overlay

#endif
