#pragma once
#include <juce_core/juce_core.h>
#include <map>

// Lampenbibliothek aus QLC+ (Apache-Lizenz 2.0), umgewandelt mit tools/convert_qlc.py.
// Zeile: Hersteller <Tab> Modell <Tab> Typ <Tab> Modus <Tab> Kanalbelegung
namespace light
{
struct LibraryMode { juce::String name, map; };
struct LibraryLamp { juce::String maker, model, type, search; std::vector<LibraryMode> modes; };

inline std::vector<LibraryLamp> readLibrary(const void* gzip, size_t size)
{
    juce::MemoryInputStream raw(gzip, size, false);
    juce::GZIPDecompressorInputStream in(&raw, false, juce::GZIPDecompressorInputStream::gzipFormat);
    std::vector<LibraryLamp> lamps;
    for (auto& line : juce::StringArray::fromLines(in.readEntireStreamAsString()))
    {
        const auto t = juce::StringArray::fromTokens(line, "\t", "");
        if (t.size() != 5) continue;
        if (lamps.empty() || lamps.back().maker != t[0] || lamps.back().model != t[1])
            lamps.push_back({ t[0], t[1], t[2], (t[0] + " " + t[1] + " " + t[2]).toLowerCase(), {} });
        lamps.back().modes.push_back({ t[3], t[4] });
    }
    return lamps;
}
inline std::vector<int> searchLibrary(const std::vector<LibraryLamp>& lamps, const juce::String& query)
{
    const auto words = juce::StringArray::fromTokens(query.toLowerCase(), " ", "");
    std::vector<int> result;
    for (int i = 0; i < (int) lamps.size(); ++i)
    {
        bool all = true;
        for (auto& w : words) all = all && (w.isEmpty() || lamps[(size_t) i].search.contains(w));
        if (all) result.push_back(i);
    }
    return result;
}
}
