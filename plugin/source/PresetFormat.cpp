#include "PresetFormat.h"
#include <juce_audio_basics/juce_audio_basics.h>
using namespace singular;
using juce::String; using juce::var;

PresetState::PresetState() { const auto& t = paramTable(); for (int i = 0; i < P_COUNT; ++i) values[(size_t) i] = t[(size_t) i].def; }

namespace PresetFormat {
static const juce::StringArray& fxIds() {
    static const juce::StringArray ids = [] { juce::StringArray a; const auto j = juce::JSON::parse (String (paramTableJson())); if (auto* l = j["fxIds"].getArray()) for (auto& v : *l) a.add (v.toString()); return a; }();
    return ids;
}

var tableToVar (const UserTableData& t) {
    if (t.isEmpty()) return {};
    juce::MemoryBlock b (t.cycles.size() * 2); auto* d = static_cast<char*> (b.getData());
    for (size_t i = 0; i < t.cycles.size(); ++i) {
        const int v = juce::roundToInt (juce::jlimit (-1.f, 1.f, t.cycles[i]) * 32767.f);
        d[i * 2] = (char) (v & 255); d[i * 2 + 1] = (char) ((v >> 8) & 255);
    }
    auto* o = new juce::DynamicObject(); var v (o);
    o->setProperty ("name", t.name); if (t.keepLevels) o->setProperty ("keepLevels", true); o->setProperty ("frames", t.frames); o->setProperty ("size", t.size); o->setProperty ("data", juce::Base64::toBase64 (b.getData(), b.getSize()));
    return v;
}
UserTableData tableFromVar (const var& v) {
    UserTableData t; if (! v.isObject()) return t;
    const int frames = v["frames"], size = v["size"];
    if (frames < 1 || frames > 64 || size < 16 || size > 2048) return t;
    juce::MemoryOutputStream out; if (! juce::Base64::convertFromBase64 (out, v["data"].toString()) || out.getDataSize() != (size_t) (frames * size * 2)) return t;
    t.name = v["name"].toString().substring (0, 40); t.frames = frames; t.size = size; t.keepLevels = v.getProperty ("keepLevels", false); t.cycles.resize ((size_t) (frames * size));
    const auto* d = static_cast<const char*> (out.getData());
    for (size_t i = 0; i < t.cycles.size(); ++i) t.cycles[i] = (float) (juce::int16) juce::ByteOrder::littleEndianShort (d + i * 2) / 32767.f;
    return t;
}

var toVar (const PresetState& s) {
    const auto& table = paramTable();
    auto* o = new juce::DynamicObject(); var root (o);
    o->setProperty ("format", "singular-preset"); o->setProperty ("version", 1);
    o->setProperty ("name", s.info.name); o->setProperty ("category", s.info.category); o->setProperty ("description", s.info.description);
    juce::Array<var> tags; for (auto& t : s.info.tags) tags.add (t); o->setProperty ("tags", tags);
    if (s.info.bpm > 0) o->setProperty ("bpm", s.info.bpm);
    if (s.info.preview.isObject()) o->setProperty ("preview", s.info.preview);
    auto* params = new juce::DynamicObject(); o->setProperty ("params", var (params));
    for (int i = 0; i < P_COUNT; ++i) {
        if (i >= P_ORDER && i < P_LFOPTS) continue;                                  // written below, by name
        const auto& p = table[(size_t) i]; const float v = s.values[(size_t) i];
        if (std::abs (v - p.def) <= 1e-6f * juce::jmax (1.f, std::abs (p.def))) continue;
        params->setProperty (juce::Identifier (String (p.id)), p.curve == Curve::Choice ? var (String (p.choices[(size_t) juce::roundToInt (v)])) : var ((double) v));
    }
    juce::Array<var> mods;
    for (int m = 0; m < kNumModSlots; ++m) {
        const int src = (int) s.values[(size_t) (P_MOD + m * 3)], dst = (int) s.values[(size_t) (P_MOD + m * 3 + 1)];
        if (src <= 0 || src >= SrcCount || dst < 0 || dst >= P_COUNT) continue;
        auto* r = new juce::DynamicObject(); r->setProperty ("src", String (modSourceIds()[(size_t) src])); r->setProperty ("dst", String (table[(size_t) dst].id)); r->setProperty ("amt", (double) s.values[(size_t) (P_MOD + m * 3 + 2)]);
        if (m != mods.size()) r->setProperty ("slot", m + 1);        // an empty line before it: keep the number, automation of "Amount 5" depends on it
        mods.add (var (r));
    }
    o->setProperty ("mods", mods);
    juce::Array<var> order; for (int k = 0; k < kNumFx; ++k) order.add (fxIds()[(int) s.values[(size_t) (P_ORDER + k)]]); o->setProperty ("fxOrder", order);
    if (std::any_of (s.tables.begin(), s.tables.end(), [] (auto& x) { return ! x.isEmpty(); })) { juce::Array<var> t; for (auto& x : s.tables) t.add (tableToVar (x)); o->setProperty ("userTables", t); }
    return root;
}

bool fromVar (const var& j, PresetState& out) {
    if (j["format"].toString() != "singular-preset") return false;
    const auto* params = j["params"].getDynamicObject(); if (params == nullptr) return false;
    const auto& table = paramTable(); PresetState s;
    for (const auto& kv : params->getProperties()) {
        const int i = paramIndex (kv.name.toString().toStdString()); if (i < 0) continue;     // written by a newer version
        const auto& p = table[(size_t) i];
        if (kv.value.isString()) { for (size_t c = 0; c < p.choices.size(); ++c) if (kv.value.toString() == String (p.choices[c])) s.values[(size_t) i] = (float) c; }
        else if (const double v = kv.value; std::isfinite (v)) s.values[(size_t) i] = juce::jlimit (p.min, p.max, (float) v);
    }
    for (int m = 0; m < kNumModSlots; ++m) { s.values[(size_t) (P_MOD + m * 3)] = 0; s.values[(size_t) (P_MOD + m * 3 + 1)] = -1; s.values[(size_t) (P_MOD + m * 3 + 2)] = 0; }
    if (const auto* mods = j["mods"].getArray()) for (int at = 0; at < juce::jmin (kNumModSlots, mods->size()); ++at) {
        const auto& r = mods->getReference (at); const int slot = (int) r["slot"], m = slot >= 1 && slot <= kNumModSlots ? slot - 1 : at; const auto id = r["src"].toString().toStdString(); int src = 0;
        for (int k = 1; k < SrcCount; ++k) if (modSourceIds()[(size_t) k] == id) src = k;
        const int dst = paramIndex (r["dst"].toString().toStdString()); if (src == 0 || dst < 0) continue;
        s.values[(size_t) (P_MOD + m * 3)] = (float) src; s.values[(size_t) (P_MOD + m * 3 + 1)] = (float) dst; s.values[(size_t) (P_MOD + m * 3 + 2)] = juce::jlimit (-1.f, 1.f, (float) (double) r["amt"]);
    }
    if (const auto* order = j["fxOrder"].getArray(); order != nullptr && order->size() == kNumFx) for (int k = 0; k < kNumFx; ++k) s.values[(size_t) (P_ORDER + k)] = (float) juce::jmax (0, fxIds().indexOf (order->getReference (k).toString()));
    if (const auto* t = j["userTables"].getArray()) for (int k = 0; k < juce::jmin (kUserTables, t->size()); ++k) s.tables[(size_t) k] = tableFromVar (t->getReference (k));
    sanitise (s.values.data());
    s.info.name = j["name"].toString().substring (0, 60); s.info.category = j["category"].toString(); s.info.description = j["description"].toString(); s.info.preview = j["preview"]; s.info.bpm = juce::jlimit (0.0, 400.0, (double) j["bpm"]);
    if (const auto* t = j["tags"].getArray()) for (auto& x : *t) s.info.tags.add (x.toString());
    out = std::move (s); return true;
}

String formatValue (int i, float v) {
    const auto& p = paramTable()[(size_t) i];
    if (p.curve == Curve::Choice) return String (p.choices[(size_t) juce::jlimit (0, (int) p.choices.size() - 1, juce::roundToInt (v))]);
    if (p.curve == Curve::Toggle) return v > .5f ? "On" : "Off";
    if (p.unit == "note") return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 4);
    if (p.curve == Curve::Integer) return String (juce::roundToInt (v)) + (p.unit.empty() ? "" : " " + String (p.unit));
    if (p.unit == "%") return String (v * 100, 1) + " %";
    if (p.unit == "pan") return std::abs (v) < .005f ? String ("C") : String (juce::roundToInt (std::abs (v) * 100)) + (v < 0 ? " L" : " R");
    if (p.unit == "s") return v < 1 ? String (v * 1000, v < .01f ? 2 : 1) + " ms" : String (v, 2) + " s";
    if (p.unit == "Hz") return v >= 1000 ? String (v / 1000, 2) + " kHz" : String (v, v < 10 ? 2 : 1) + " Hz";
    return String (v, 2) + (p.unit.empty() ? "" : " " + String (p.unit));
}
float parseValue (int i, const String& text) {
    const auto& p = paramTable()[(size_t) i]; const auto t = text.trim().toLowerCase();
    if (p.curve == Curve::Choice) { for (size_t c = 0; c < p.choices.size(); ++c) if (String (p.choices[c]).equalsIgnoreCase (text.trim())) return (float) c; }
    if (p.curve == Curve::Toggle && t.containsAnyOf ("onf")) return t.startsWith ("on") ? 1.f : 0.f;
    if (p.unit == "note" && t.isNotEmpty() && juce::CharacterFunctions::isLetter (t[0])) { for (int n = 0; n < 128; ++n) if (juce::MidiMessage::getMidiNoteName (n, true, true, 4).equalsIgnoreCase (t)) return (float) n; }
    float v = t.replaceCharacter (',', '.').getFloatValue();
    if (p.unit == "%") v *= .01f;
    if (p.unit == "pan") { if (t.startsWithChar ('c')) return 0; v *= t.containsChar ('l') ? -.01f : .01f; }
    if (p.unit == "s" && t.contains ("ms")) v *= .001f;
    if (p.unit == "Hz" && t.containsChar ('k')) v *= 1000;
    return juce::jlimit (p.min, p.max, v);
}
}
