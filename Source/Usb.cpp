#include "Usb.h"
#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <objbase.h>
 #include <setupapi.h>
 #include <winusb.h>
 #include <algorithm>
 #include <cctype>
 #ifdef _MSC_VER
  #pragma comment(lib, "setupapi.lib")
  #pragma comment(lib, "winusb.lib")
  #pragma comment(lib, "ole32.lib")
  #pragma comment(lib, "advapi32.lib")
 #endif

namespace
{
std::string upper(std::string s) { for (auto& c : s) c = (char) std::toupper((unsigned char) c); return s; }

std::string hardwareId(HDEVINFO set, SP_DEVINFO_DATA& dev)
{
    char buffer[1024] {};
    SetupDiGetDeviceRegistryPropertyA(set, &dev, SPDRP_HARDWAREID, nullptr, (PBYTE) buffer, sizeof(buffer) - 2, nullptr);
    return upper(buffer);
}
std::string registryValue(HDEVINFO set, SP_DEVINFO_DATA& dev, const char* name)
{
    HKEY key = SetupDiOpenDevRegKey(set, &dev, DICS_FLAG_GLOBAL, 0, DIREG_DEV, KEY_READ);
    if (key == INVALID_HANDLE_VALUE) return {};
    char buffer[256] {};
    DWORD size = sizeof(buffer) - 2;
    const auto result = RegQueryValueExA(key, name, nullptr, nullptr, (LPBYTE) buffer, &size);
    RegCloseKey(key);
    return result == ERROR_SUCCESS ? std::string(buffer) : std::string();
}
struct Udmx { HANDLE file; WINUSB_INTERFACE_HANDLE usb; };
}

std::vector<UsbDmx> scanUsbDmx()
{
    std::vector<UsbDmx> found;
    HDEVINFO set = SetupDiGetClassDevsA(nullptr, nullptr, nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (set == INVALID_HANDLE_VALUE) return found;
    SP_DEVINFO_DATA dev {};
    dev.cbSize = sizeof(dev);
    for (DWORD i = 0; SetupDiEnumDeviceInfo(set, i, &dev); ++i)
    {
        const auto id = hardwareId(set, dev);
        const bool ftdi = id.find("VID_0403") != std::string::npos && id.find("PID_6001") != std::string::npos;
        const bool ch340 = id.find("VID_1A86") != std::string::npos;
        if (id.find("VID_16C0&PID_05DC") != std::string::npos) { found.push_back({ UsbDmx::Udmx, {} }); continue; }
        if (! ftdi && ! ch340) continue;
        const auto port = registryValue(set, dev, "PortName");
        if (port.rfind("COM", 0) == 0) found.push_back({ ftdi ? UsbDmx::Ftdi : UsbDmx::Ch340, port });
    }
    SetupDiDestroyDeviceInfoList(set);
    return found;
}

bool probeDmxPro(const std::string& port)
{
    const std::string path = "\\\\.\\" + port;
    HANDLE h = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DCB dcb {}; dcb.DCBlength = sizeof(dcb);
    GetCommState(h, &dcb);
    dcb.BaudRate = CBR_57600; dcb.ByteSize = 8; dcb.StopBits = ONESTOPBIT; dcb.Parity = NOPARITY;
    SetCommState(h, &dcb);
    COMMTIMEOUTS t {}; t.ReadTotalTimeoutConstant = 200; t.WriteTotalTimeoutConstant = 100;
    SetCommTimeouts(h, &t);
    const unsigned char ask[] { 0x7E, 3, 2, 0, 0, 0, 0xE7 }; // Get Widget Parameters
    unsigned char answer[16] {};
    DWORD done = 0;
    const bool ok = WriteFile(h, ask, sizeof(ask), &done, nullptr) && ReadFile(h, answer, sizeof(answer), &done, nullptr)
                    && done >= 2 && answer[0] == 0x7E && answer[1] == 3;
    CloseHandle(h);
    return ok;
}

void* udmxOpen()
{
    // Zadig/WinUSB legt je Geraet eine Schnittstellen-GUID in der Registry ab
    std::wstring guidText;
    HDEVINFO all = SetupDiGetClassDevsA(nullptr, "USB", nullptr, DIGCF_PRESENT | DIGCF_ALLCLASSES);
    if (all == INVALID_HANDLE_VALUE) return nullptr;
    SP_DEVINFO_DATA dev {};
    dev.cbSize = sizeof(dev);
    for (DWORD i = 0; guidText.empty() && SetupDiEnumDeviceInfo(all, i, &dev); ++i)
    {
        if (hardwareId(all, dev).find("VID_16C0&PID_05DC") == std::string::npos) continue;
        auto guid = registryValue(all, dev, "DeviceInterfaceGUIDs");
        if (guid.empty()) guid = registryValue(all, dev, "DeviceInterfaceGUID");
        guidText.assign(guid.begin(), guid.end());
    }
    SetupDiDestroyDeviceInfoList(all);
    GUID guid {};
    if (guidText.empty() || CLSIDFromString(guidText.c_str(), &guid) != NOERROR) return nullptr;

    void* result = nullptr;
    HDEVINFO set = SetupDiGetClassDevsA(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return nullptr;
    SP_DEVICE_INTERFACE_DATA iface {};
    iface.cbSize = sizeof(iface);
    for (DWORD i = 0; result == nullptr && SetupDiEnumDeviceInterfaces(set, nullptr, &guid, i, &iface); ++i)
    {
        alignas(SP_DEVICE_INTERFACE_DETAIL_DATA_A) char buffer[1024];
        auto* detail = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_A*>(buffer);
        detail->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_A);
        if (! SetupDiGetDeviceInterfaceDetailA(set, &iface, detail, sizeof(buffer), nullptr, nullptr)) continue;
        if (upper(detail->DevicePath).find("VID_16C0&PID_05DC") == std::string::npos) continue;
        HANDLE file = CreateFileA(detail->DevicePath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (file == INVALID_HANDLE_VALUE) continue;
        WINUSB_INTERFACE_HANDLE usb {};
        if (WinUsb_Initialize(file, &usb))
        {
            ULONG timeout = 200;
            WinUsb_SetPipePolicy(usb, 0, PIPE_TRANSFER_TIMEOUT, sizeof(timeout), &timeout);
            result = new Udmx { file, usb };
        }
        else CloseHandle(file);
    }
    SetupDiDestroyDeviceInfoList(set);
    return result;
}
bool udmxSend(void* handle, const unsigned char* data)
{
    auto* u = static_cast<Udmx*>(handle);
    WINUSB_SETUP_PACKET packet {};
    packet.RequestType = 0x40; // Vendor, Geraet, Ausgang
    packet.Request = 2;        // SetMultiChannel
    packet.Value = 512;
    packet.Index = 0;
    packet.Length = 512;
    ULONG sent = 0;
    return WinUsb_ControlTransfer(u->usb, packet, const_cast<PUCHAR>(data), 512, &sent, nullptr) && sent == 512;
}
void udmxClose(void* handle)
{
    if (handle == nullptr) return;
    auto* u = static_cast<Udmx*>(handle);
    WinUsb_Free(u->usb);
    CloseHandle(u->file);
    delete u;
}
#else
std::vector<UsbDmx> scanUsbDmx() { return {}; }
bool probeDmxPro(const std::string&) { return false; }
void* udmxOpen() { return nullptr; }
bool udmxSend(void*, const unsigned char*) { return false; }
void udmxClose(void*) {}
#endif
