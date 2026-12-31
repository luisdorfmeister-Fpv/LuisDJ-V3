#include "Serial.h"
#ifdef _WIN32
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <cstdio>

void* serialOpen(const char* port, bool openDmx)
{
    char path[64];
    std::snprintf(path, sizeof(path), "\\\\.\\%s", port);
    HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return nullptr;
    DCB dcb {}; dcb.DCBlength = sizeof(dcb);
    GetCommState(h, &dcb);
    dcb.BaudRate = openDmx ? 250000 : CBR_57600; dcb.ByteSize = 8; dcb.StopBits = openDmx ? TWOSTOPBITS : ONESTOPBIT; dcb.Parity = NOPARITY;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    SetCommState(h, &dcb);
    COMMTIMEOUTS t {}; t.WriteTotalTimeoutConstant = 100;
    SetCommTimeouts(h, &t);
    return h;
}
bool serialBreak(void* h)
{
    if (! SetCommBreak((HANDLE) h)) return false;
    Sleep(1);
    return ClearCommBreak((HANDLE) h) != 0;
}
bool serialWrite(void* h, const unsigned char* data, int size)
{
    DWORD written = 0;
    return WriteFile((HANDLE) h, data, (DWORD) size, &written, nullptr) && written == (DWORD) size;
}
void serialClose(void* h) { if (h != nullptr) CloseHandle((HANDLE) h); }
#else
 #include <fcntl.h>
 #include <unistd.h>

void* serialOpen(const char* port, bool openDmx)
{
    if (openDmx) return nullptr; // Open DMX nur unter Windows
    const int fd = ::open(port, O_WRONLY | O_NOCTTY | O_NONBLOCK);
    return fd < 0 ? nullptr : new int(fd);
}
bool serialBreak(void*) { return false; }
bool serialWrite(void* h, const unsigned char* data, int size) { return ::write(*static_cast<int*>(h), data, (size_t) size) == size; }
void serialClose(void* h) { if (h != nullptr) { ::close(*static_cast<int*>(h)); delete static_cast<int*>(h); } }
#endif
