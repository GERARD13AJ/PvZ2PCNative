// SPDX-License-Identifier: MIT
#ifndef PVZ2NATIVE_DEX_HOOKS_ANDROID_PLATFORM_H
#define PVZ2NATIVE_DEX_HOOKS_ANDROID_PLATFORM_H

#include <pvz2native/dex/dex.h>
#include <pvz2native/elf32/elf32_loader.h>

namespace pvz2native {

struct GuestRuntime;

namespace dex {

void register_android_platform(HookTable &t);

/* M0.8.44: delivers the GluCentralServices timers that scheduleEvent queued
 * (AndroidPlatform.onTimerEvent) once they are due. Call between frames on
 * the game thread. */
void pump_glu_timers(pvz2_elf_image_t *img, GuestRuntime *rt);

}  // namespace dex
}  // namespace pvz2native

#endif
