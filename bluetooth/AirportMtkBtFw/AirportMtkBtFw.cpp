//
//  AirportMtkBtFw.cpp
//  AirportMtkBtFw
//
//  Created by laobamac on 2026/5/30.
//  Copyright © 2026 Aswini Soni (@Arxusion). All rights reserved.
//

#include "BtMtk.h"
#include <pexpert/pexpert.h>

#include "../AirportMtkBtPatcher/MtkBtIds.hpp"
#include "AirportMtkBtFw.hpp"
#include <libkern/libkern.h>
#include <libkern/OSKextLib.h>
#include <libkern/version.h>
#include <libkern/OSTypes.h>
#include <IOKit/usb/StandardUSB.h>
#include "Hci.h"
#include "linux.h"
#include "Log.h"

#define super IOService
OSDefineMetaClassAndStructors(AirportMtkBtFw, IOService)

enum { kMyOffPowerState = 0, kMyOnPowerState = 1 };

#define kIOPMPowerOff 0

static IOPMPowerState myTwoStates[2] =
{
    {1, kIOPMPowerOff, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {1, kIOPMPowerOn, kIOPMPowerOn, kIOPMPowerOn, 0, 0, 0, 0, 0, 0, 0, 0}
};

bool AirportMtkBtFw::init(OSDictionary *dictionary)
{
    XYLog("Driver init()\n");
    return super::init(dictionary);
}

void AirportMtkBtFw::free()
{
    XYLog("Driver free()\n");
    super::free();
}

bool AirportMtkBtFw::start(IOService *provider)
{
    XYLog("Driver Start()\n");
    char fwName[64] {};
    m_pDevice = OSDynamicCast(IOUSBHostDevice, provider);
    if (m_pDevice == NULL) {
        XYLog("Driver Start fail, not usb device\n");
        return false;
    }
    // Check the physical descriptor again at start, before opening the device.
    const auto *physical = m_pDevice->getDeviceDescriptor();
    if (!physical || !MtkBtIds::isKnownMtkBtUsbId(USBToHost16(physical->idVendor),
                                                 USBToHost16(physical->idProduct))) {
        m_pDevice = nullptr;
        return false;
    }
    if (!super::start(provider)) {
        m_pDevice = nullptr;
        return false;
    }

    PMinit();
    registerPowerDriver(this, myTwoStates, 2);
    provider->joinPMtree(this);
    makeUsable();

    if (!m_pDevice->open(this)) {
        XYLog("start fail, can not open device\n");
        publishReg(false, nullptr);
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    // Scope the identity to this USB service. Re-enumeration creates a new
    // service and requires a fresh descriptor check before setConfiguration.
    // Publish the verified parent before setConfiguration creates children.
    // Keep the physical descriptor unchanged for the firmware loader.
    int skip = 0;
    const bool srs = version_major >= 25 &&
        !PE_parse_boot_argn("-mtkbtno7921srs", &skip, sizeof(skip));
    if (!m_pDevice->setProperty(MtkBtIds::kPhysicalMatch, true) ||
        (srs && !MtkBtIds::presentSrs(m_pDevice))) {
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }
    m_pDevice->setProperty("FirmwareLoaded", false);
    m_pBTMtk = new BtMtk();
    if (!m_pBTMtk || !m_pBTMtk->initWithDevice(this, m_pDevice)) {
        XYLog("start fail, can not init device\n");
        publishReg(false, nullptr);
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }

    XYLog("BT init succeed\n");
    if (!m_pBTMtk->setup()) {
        publishReg(false, nullptr);
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }
    m_pBTMtk->getFirmwareName(fwName, sizeof(fwName));
    // Publish firmware-ready properties before releasing exclusive ownership
    // so bluetoothd observes the final state as soon as it can open the device.
    // Close firmware pipes before advertising readiness to bluetoothd.
    // Keep the device open exclusively until the last property is published.
    OSSafeReleaseNULL(m_pBTMtk);
    if (m_pDevice->isInactive() || (srs && !MtkBtIds::presentSrs(m_pDevice))) {
        publishReg(false, nullptr);
        cleanUp();
        PMstop();
        super::stop(provider);
        return false;
    }
    publishReg(true, fwName);
    m_pDevice->close(this);
    m_pDevice = nullptr;
    return true;
}

void AirportMtkBtFw::publishReg(bool isSucceed, const char *fwName)
{
    if (isSucceed && fwName) {
        OSString *fwNameString = OSString::withCString(fwName);
        if (fwNameString) {
            setProperty("fw_name", fwNameString);
            fwNameString->release();
        }
    }
    if (isSucceed && version_major >= 21) {
        m_pDevice->setName("Bluetooth USB Host Controller");
    }
    m_pDevice->setProperty("FirmwareLoaded", isSucceed);
}

void AirportMtkBtFw::cleanUp()
{
    XYLog("Clean up...\n");
    OSSafeReleaseNULL(m_pBTMtk);
    if (m_pDevice) {
        if (m_pDevice->isOpen(this)) {
            m_pDevice->close(this);
        }
        m_pDevice = NULL;
    }
}

IOReturn AirportMtkBtFw::setPowerState(unsigned long powerStateOrdinal, IOService *whatDevice)
{
    return IOPMAckImplied;
}

void AirportMtkBtFw::stop(IOService *provider)
{
    XYLog("Driver Stop()\n");
    PMstop();
    super::stop(provider);
}

IOService *AirportMtkBtFw::probe(IOService *provider, SInt32 *score)
{
    XYLog("Driver Probe()\n");
    if (!super::probe(provider, score)) {
        XYLog("super probe failed\n");
        return NULL;
    }
    m_pDevice = OSDynamicCast(IOUSBHostDevice, provider);
    if (!m_pDevice) {
        XYLog("is not usb device\n");
        return NULL;
    }
    const auto *descriptor = m_pDevice->getDeviceDescriptor();
    if (!descriptor) {
        m_pDevice = nullptr;
        return nullptr;
    }
    UInt16 vendorID = USBToHost16(descriptor->idVendor);
    UInt16 productID = USBToHost16(descriptor->idProduct);
    if (!MtkBtIds::isKnownMtkBtUsbId(vendorID, productID)) {
        m_pDevice = nullptr;
        return nullptr;
    }
    XYLog("name=%s, class=%s, vendorID=0x%04X, productID=0x%04X\n",
          m_pDevice->getName(), provider->metaClass->getClassName(), vendorID, productID);
    m_pDevice = NULL;
    return this;
}
