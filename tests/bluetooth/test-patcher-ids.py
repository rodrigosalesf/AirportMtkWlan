#!/usr/bin/env python3
"""Only 04ca:3802 may load firmware or trigger a remap."""
from pathlib import Path
import plistlib
import subprocess

root = Path(__file__).resolve().parents[2]
fw = root / "bluetooth/AirportMtkBtFw"
header = root / "bluetooth/AirportMtkBtPatcher/MtkBtIds.hpp"
entries = plistlib.loads((fw / "Info.plist").read_bytes())["IOKitPersonalities"]
entry, = entries.values()
assert entry["IOProviderClass"] == "IOUSBHostDevice"
assert (entry["idVendor"], entry["idProduct"]) == (0x04ca, 0x3802)
source = (fw / "AirportMtkBtFw.cpp").read_text()
start = source.split("bool AirportMtkBtFw::start(", 1)[1].split("void AirportMtkBtFw::publishReg", 1)[0]
assert start.index("isKnownMtkBtUsbId") < start.index("kPhysicalMatch") < start.index("initWithDevice")
assert "isKnownMtkBtUsbId" in source.split("AirportMtkBtFw::probe(", 1)[1]
out = root / "build/tests/bluetooth"
out.mkdir(parents=True, exist_ok=True)
cpp = out / "patcher_ids.cpp"
exe = out / "patcher_ids"
cpp.write_text(f'#include "{header}"\n' + r"""
#include <cassert>
using namespace MtkBtIds;
int main() {
    assert(!isKnownMtkBtUsbId(kBamMt7922Vid, kBamMt7922Pid));
    assert(!isKnownMtkBtUsbId(0x0e8d, 0x7961));
    assert(!isKnownMtkBtUsbId(0x0489, 0xe0cd));
    for (unsigned i = 0; i <= 0xffff; ++i) {
        assert(isKnownMtkBtUsbId(i, 0x3802) == (i == 0x04ca));
        assert(isKnownMtkBtUsbId(0x04ca, i) == (i == 0x3802));
        assert(shouldRemapBamUsbId(0x04ca, i, true) == (i == 0x3802));
        assert(!shouldRemapBamUsbId(0x04ca, i, false));
    }
}
""")
subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-fsanitize=address,undefined",
                str(cpp), "-o", str(exe)], check=True)
subprocess.run([str(exe)], check=True)
print("PASS: single physical ID and SRS presentation separation")
