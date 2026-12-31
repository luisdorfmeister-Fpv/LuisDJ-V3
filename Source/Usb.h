#pragma once
#include <string>
#include <vector>

// Sucht angesteckte DMX-Interfaces (nur Windows). Eigene Datei, damit windows.h nicht mit JUCE kollidiert.
struct UsbDmx
{
    enum Kind { Ftdi, Pro, Ch340, Udmx };
    Kind kind = Ftdi;
    std::string port; // COM3 ... bei uDMX leer
};
std::vector<UsbDmx> scanUsbDmx();
bool probeDmxPro(const std::string& port); // antwortet das Geraet wie ein Enttec USB Pro?
// uDMX (16C0:05DC) braucht den Treiber WinUSB
void* udmxOpen();
bool udmxSend(void* handle, const unsigned char* data512);
void udmxClose(void* handle);
