#pragma once

namespace Mt7921Recovery {
constexpr bool targetPci(unsigned vendor, unsigned product) {
    return vendor == 0x14c3 && product == 0x7961;
}

// Recheck identity after S3. A disappearing device can read as all ones.
template<class Device>
bool ready(Device &dev, unsigned commandOffset, unsigned memory, unsigned master) {
    if (dev.isInactive() || dev.configRead32(0) != 0x796114c3u)
        return false;
    unsigned cmd = dev.configRead16(commandOffset);
    if (cmd == 0xffff)
        return false;
    if (!(cmd & memory))
        dev.setMemoryEnable(true);
    if (!(cmd & master))
        dev.setBusMasterEnable(true);
    if ((cmd & (memory | master)) != (memory | master))
        cmd = dev.configRead16(commandOffset);
    return cmd != 0xffff && (cmd & (memory | master)) == (memory | master);
}

// Only wait for a missing child. Opening an interface and sending firmware
// are separate, single-shot operations. No added delay on successful probes.
template<class Active, class Scan, class Sleep>
bool waitForHci(unsigned vendor, unsigned product, Active active, Scan scan, Sleep sleepMs) {
    const unsigned retries = vendor == 0x04ca && product == 0x3802 ? 3 : 0;
    for (unsigned attempt = 0; attempt <= retries; ++attempt) {
        if (!active())
            return false;
        if (attempt) {
            sleepMs(10u << (attempt - 1));
            if (!active())
                return false;
        }
        if (scan())
            return active();
    }
    return false;
}
}
