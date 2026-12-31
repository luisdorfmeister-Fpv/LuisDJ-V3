#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include "Serial.h"
#include "Usb.h"

// Sendet die DMX-Universen ca. 40x pro Sekunde in einem eigenen Thread (unabhaengig von der Oberflaeche).
class DmxOutput : private juce::Thread
{
public:
    enum Mode { Off, ArtNet, Sacn, UsbPro, OpenDmx, UDmx };
    static constexpr int numUniverses = 4;
    using Universe = std::array<juce::uint8, 512>;
    using Frame = std::array<Universe, numUniverses>;

    DmxOutput() : juce::Thread("dmx") { startThread(); }
    ~DmxOutput() override
    {
        { const juce::ScopedLock sl(lock); for (auto& u : frame) u.fill(0); }
        wait(80); // noch einmal "alles aus" senden
        stopThread(1000);
    }
    void configure(int newMode, const juce::String& newTarget, int newUniverse)
    {
        const juce::ScopedLock sl(lock);
        mode = newMode; target = newTarget.trim(); base = newUniverse; changed = true;
    }
    void set(const Frame& data, int universesUsed) { const juce::ScopedLock sl(lock); frame = data; used = juce::jlimit(1, numUniverses, universesUsed); }
    juce::String status() const { const juce::ScopedLock sl(lock); return state; }

    static std::vector<juce::uint8> artNetPacket(const Universe& d, int universe, juce::uint8 sequence)
    {
        std::vector<juce::uint8> p { 'A', 'r', 't', '-', 'N', 'e', 't', 0, 0x00, 0x50, 0, 14, sequence, 0,
                                     (juce::uint8) (universe & 0xff), (juce::uint8) ((universe >> 8) & 0x7f), 2, 0 };
        p.insert(p.end(), d.begin(), d.end());
        return p;
    }
    static std::vector<juce::uint8> sacnPacket(const Universe& d, int universe, juce::uint8 sequence) // E1.31
    {
        std::vector<juce::uint8> p(638, 0);
        auto put = [&p](size_t at, std::initializer_list<int> bytes) { for (int b : bytes) p[at++] = (juce::uint8) b; };
        put(1, { 0x10 });
        std::memcpy(p.data() + 4, "ASC-E1.17", 9);
        put(16, { 0x72, 0x6e, 0, 0, 0, 4 });
        std::memcpy(p.data() + 22, "LuisDJ-Light-001", 16);
        put(38, { 0x72, 0x58, 0, 0, 0, 2 });
        std::memcpy(p.data() + 44, "Luis DJ", 7);
        put(108, { 100, 0, 0, sequence, 0, universe >> 8, universe & 0xff });
        put(115, { 0x72, 0x0b, 0x02, 0xa1, 0, 0, 0, 1, 0x02, 0x01, 0 });
        std::copy(d.begin(), d.end(), p.begin() + 126);
        return p;
    }
    static std::vector<juce::uint8> usbProPacket(const Universe& d)
    {
        std::vector<juce::uint8> p { 0x7E, 6, 513 & 0xff, 513 >> 8, 0 };
        p.insert(p.end(), d.begin(), d.end());
        p.push_back(0xE7);
        return p;
    }

private:
    void run() override
    {
        juce::DatagramSocket socket(true); // Broadcast erlaubt
        void* serial = nullptr;
        void* udmx = nullptr;
        juce::uint8 sequence = 1;
        int retry = 0;
        while (! threadShouldExit())
        {
            int m, u, count; juce::String t; Frame d; bool reopen;
            {
                const juce::ScopedLock sl(lock);
                m = mode; u = base; t = target; d = frame; count = used; reopen = changed; changed = false;
            }
            if (reopen) { serialClose(serial); serial = nullptr; udmxClose(udmx); udmx = nullptr; retry = 0; }
            juce::String s = "DMX aus (nur Vorschau)";
            if (m == ArtNet || m == Sacn)
            {
                bool ok = true;
                for (int k = 0; k < count; ++k)
                {
                    const int number = u + k;
                    const auto p = m == ArtNet ? artNetPacket(d[(size_t) k], number, sequence) : sacnPacket(d[(size_t) k], std::max(1, number), sequence);
                    const auto ip = t.isNotEmpty() ? t : m == ArtNet ? juce::String("255.255.255.255")
                                  : "239.255." + juce::String(std::max(1, number) >> 8) + "." + juce::String(std::max(1, number) & 255);
                    ok = socket.write(ip, m == ArtNet ? 6454 : 5568, p.data(), (int) p.size()) > 0 && ok;
                }
                sequence = (juce::uint8) (sequence == 255 ? 1 : sequence + 1);
                s = juce::String(m == ArtNet ? "Art-Net" : "sACN") + (ok ? " sendet " + juce::String(count) + " Universe(s)" : juce::String(": Senden fehlgeschlagen"));
            }
            else if (m == UsbPro || m == OpenDmx)
            {
                if (serial == nullptr && --retry < 0) { serial = serialOpen(t.toRawUTF8(), m == OpenDmx); retry = 80; }
                if (serial != nullptr)
                {
                    bool ok;
                    if (m == UsbPro) { const auto p = usbProPacket(d[0]); ok = serialWrite(serial, p.data(), (int) p.size()); }
                    else
                    {
                        std::array<juce::uint8, 513> p {}; // Startcode 0 + 512 Kanaele
                        std::copy(d[0].begin(), d[0].end(), p.begin() + 1);
                        ok = serialBreak(serial) && serialWrite(serial, p.data(), (int) p.size());
                    }
                    if (! ok) { serialClose(serial); serial = nullptr; }
                }
                s = juce::String(m == UsbPro ? "USB DMX Pro" : "Open DMX") + (serial != nullptr ? " sendet an " + t : ": Port " + t + " nicht erreichbar");
            }
            else if (m == UDmx)
            {
                if (udmx == nullptr && --retry < 0) { udmx = udmxOpen(); retry = 80; }
                if (udmx != nullptr && ! udmxSend(udmx, d[0].data())) { udmxClose(udmx); udmx = nullptr; }
                s = udmx != nullptr ? "uDMX sendet" : "uDMX nicht erreichbar (Treiber WinUSB installiert?)";
            }
            { const juce::ScopedLock sl(lock); state = s; }
            wait(m == OpenDmx ? 5 : 25);
        }
        serialClose(serial);
        udmxClose(udmx);
    }

    juce::CriticalSection lock;
    Frame frame {};
    juce::String target, state { "DMX aus" };
    int mode = Off, base = 0, used = 1;
    bool changed = false;
};
