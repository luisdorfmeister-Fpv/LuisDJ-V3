#pragma once
// Serielle Schnittstelle (eigene Datei, damit windows.h nicht mit JUCE kollidiert)
void* serialOpen(const char* port, bool openDmx);   // openDmx: 250000 Baud, 8N2
bool serialBreak(void* handle);                        // DMX-Break (nur Windows)
bool serialWrite(void* handle, const unsigned char* data, int size);
void serialClose(void* handle);
