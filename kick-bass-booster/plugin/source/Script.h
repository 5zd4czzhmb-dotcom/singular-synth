#pragma once
#include <juce_core/juce_core.h>

/** The line of JavaScript that hands an event to the page. JUCE's own emitEvent escapes with String::replace, whose time grows with the square
    of the length: 20 seconds for the table of the bank, with the window and the host waiting. This goes over the text once. */
inline juce::String hostScript (const juce::var& v) {
    const auto json = juce::JSON::toString (v, true); const auto* raw = json.toRawUTF8(); const auto size = json.getNumBytesAsUTF8();
    std::string s; s.reserve (size + size / 4 + 80); s += "window.__JUCE__.backend.emitByBackend(\"host\", '";
    for (size_t i = 0; i < size; ++i) { if (raw[i] == '\\' || raw[i] == '\'') s += '\\'; s += raw[i]; }
    s += "');"; return juce::String::fromUTF8 (s.data(), (int) s.size());
}
