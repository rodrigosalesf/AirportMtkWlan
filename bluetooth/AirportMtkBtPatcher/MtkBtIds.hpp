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

// A recreated interface may have no IDs yet. Only its verified physical
// parent can grant eligibility. Never use the alias as proof of identity.
constexpr bool eligible(bool marked, bool enabled, uint32_t vid, uint32_t pid) {
    return marked && enabled && (isKnownMtkBtUsbId(vid, pid) ||
           (vid == kBamMt7922Vid && pid == kBamMt7922Pid));
}

template<class Service>
inline bool presentSrs(Service *s) {
    if (!s || s->isInactive()) return false;
    return s->setProperty("idVendor", static_cast<uint64_t>(kBamMt7922Vid), 32) &&
           s->setProperty("idProduct", static_cast<uint64_t>(kBamMt7922Pid), 32);
}
} // namespace MtkBtIds
