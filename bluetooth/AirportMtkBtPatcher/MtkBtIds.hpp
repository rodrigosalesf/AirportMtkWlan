#pragma once
#include <stdint.h>

namespace MtkBtIds {
// These are presentation IDs only. Never select a physical device by them.
static constexpr uint16_t kBamMt7922Vid = 0x13D3;
static constexpr uint16_t kBamMt7922Pid = 0x3568;
static constexpr char kPhysicalMatch[] = "AirportMtkPhysical04CA3802";

constexpr bool isKnownMtkBtUsbId(uint32_t vid, uint32_t pid) {
    return vid == 0x04CA && pid == 0x3802;
}

constexpr bool shouldRemapBamUsbId(uint32_t vid, uint32_t pid, bool allowMt7921) {
    return allowMt7921 && isKnownMtkBtUsbId(vid, pid);
}
} // namespace MtkBtIds
