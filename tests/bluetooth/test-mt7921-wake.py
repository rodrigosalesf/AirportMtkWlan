"""Exercise production control reads and SRS policy against simulated USB devices."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
fw = root / "bluetooth/AirportMtkBtFw"
src = (fw / "USBDeviceController.cpp").read_text()
control = src[src.index("IOReturn USBDeviceController::\ncontrolRequest"):src.index("IOReturn USBDeviceController::\nreadWMTEvent")]
start = (fw / "AirportMtkBtFw.cpp").read_text().split("bool AirportMtkBtFw::start(",1)[1]
assert start.index("presentSrs") < start.index("initWithDevice")
assert start.index("OSSafeReleaseNULL(m_pBTMtk)") < start.index("publishReg(true") < start.index("m_pDevice->close")
code = r"""
#include "MtkBtIds.hpp"
#include <cassert>
#include <cstring>
using IOReturn = int;
constexpr int kIOReturnSuccess=0, kIOReturnTimeout=1, kIOReturnNoDevice=2, kIOReturnUnderrun=3;
namespace StandardUSB {
struct DeviceRequest { uint8_t bmRequestType,bRequest; uint16_t wValue,wIndex,wLength; };
}
struct Mock {
    unsigned calls=0, bytes=0, vendor=0, product=0;
    bool gone=false, open=true;
    int first=1, second=0;
    bool isInactive(){return gone;}
    bool isOpen(Mock*){return open;}
    bool setProperty(const char *key, uint64_t v, int) {
        if (!strcmp(key,"idVendor")) vendor=v; else product=v;
        return true;
    }
    int deviceRequest(Mock*, StandardUSB::DeviceRequest&,void*,uint32_t& n,uint32_t timeout) {
        ++calls;
        assert(calls<=2);
        if (calls==2) assert(timeout==500);
        n=calls==1?bytes:4;
        return calls==1?first:second;
    }
};
Mock *unplug=nullptr;
void IOSleep(unsigned ms){assert(ms==40); if(unplug) unplug->gone=true;}
struct USBDeviceController {
    Mock *m_pDevice,*m_pClient;
    int controlRequest(uint8_t,uint8_t,uint16_t,uint16_t,void*,uint16_t,uint32_t);
};
""" + control + r"""
int main(){
    using namespace MtkBtIds;
    assert(eligible(true,true,0x04ca,0x3802));
    assert(eligible(true,true,0x13d3,0x3568));
    assert(!eligible(false,true,0x13d3,0x3568));
    assert(!eligible(true,false,0x04ca,0x3802));
    assert(!eligible(true,true,0x04f2,0xb773));
    Mock child;
    assert(presentSrs(&child) && child.vendor==0x13d3 && child.product==0x3568);
    child.gone=true; assert(!presentSrs(&child));
    for(int i=0;i<8;i++){
        Mock device, client;
        USBDeviceController usb{&device,&client};
        unplug=i==2?&device:nullptr;
        if(i==1) device.second=1;
        if(i==3) device.open=false;
        if(i==4 || i==5) device.bytes=2;
        if(i==5 || i==7) device.first=0;
        if(i==7) device.bytes=4;
        int rc=usb.controlRequest(i==6?0x40:0xc0,0x63,0,0,nullptr,4,2000);
        const int expected[]={0,1,2,2,1,3,1,0};
        assert(rc==expected[i] && device.calls==(i<2?2u:1u));
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "wake"
    subprocess.run(["clang++", "-std=c++20", "-fsanitize=address,undefined", "-I",
                    str(root/"bluetooth/AirportMtkBtPatcher"), "-x", "c++", "-", "-o", str(binary)],
                   input=code, text=True, check=True)
    subprocess.run([binary], check=True)
print("PASS: MT7921 wake ordering, alias filtering, detach and bounded EP0 retry")
