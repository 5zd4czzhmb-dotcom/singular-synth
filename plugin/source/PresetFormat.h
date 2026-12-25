// Reads and writes the preset format shared with the web app (see docs/TECHNIQUE.md).
#pragma once
#include <juce_core/juce_core.h>
#include <singular/Params.h>
#include <array>

constexpr int kUserTables = 6;          // User A to F
struct UserTableData {                 // raw cycles, as drawn or extracted by the user
    juce::String name; int frames = 0, size = 0; bool keepLevels = false; std::vector<float> cycles;
    bool isEmpty() const { return frames == 0; }
};
struct PresetInfo { juce::String name { "Init" }, category { "Init" }, description { "One saw wave, filter open: a clean starting point." }; juce::StringArray tags; juce::var preview; double bpm = 0; bool dirty = false; };
struct PresetState {
    std::array<float, singular::P_COUNT> values {};
    PresetInfo info;
    std::array<UserTableData, kUserTables> tables;
    PresetState();
};

namespace PresetFormat {
juce::var toVar (const PresetState&);
bool fromVar (const juce::var&, PresetState&);          // false when it is not a SINGULAR preset; the state is then untouched
juce::var tableToVar (const UserTableData&);
UserTableData tableFromVar (const juce::var&);
juce::String formatValue (int param, float real);
float parseValue (int param, const juce::String&);
}
