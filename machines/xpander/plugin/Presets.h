// UNIT XP (Transistor Labs fork): patches as data, the user's preset library, and SysEx files.
//
// A single patch is 196 bytes (EditParams.h), its last 8 the name in ASCII. On the wire, as the unit
// dumps it: F0 10 02 01 00 <program> <196 bytes, each its low 7 bits and then its top bit> F7.
#pragma once

#include "EditParams.h"

#include <juce_core/juce_core.h>

#include <set>
#include <vector>

namespace xpander::presets {

using edit::Patch;

juce::String nameOf(const Patch &p);
void setName(Patch &p, const juce::String &name); // 8 characters, as the unit's displays have them
std::vector<uint8_t> sysex(const Patch &p, int program);
std::vector<Patch> parseFile(const juce::MemoryBlock &data); // every single patch in a .syx file, in order

// The user's presets, one .syx file each (so they load on a real Xpander or Matrix-12 too), and an
// index with the long name, category and favourite flag; the favourites among the unit's programs.
class Library {
public:
	struct Entry {
		juce::String name, category;
		bool favourite = false;
		juce::File file;
		Patch patch{};
	};

	Library() { load(); }
	static juce::File folder(); // .../Transistor Labs/UNIT XP

	const std::vector<Entry> &entries() const { return m_entries; }
	int add(const juce::String &name, const juce::String &category, const Patch &patch); // index of the new entry
	void update(int index, const juce::String &name, const juce::String &category, bool favourite);
	void replacePatch(int index, const Patch &patch);
	void remove(int index);
	void saveIndex();

	std::set<int> unitFavourites;
	static const juce::StringArray &categories();

private:
	void load();
	juce::File presetFolder() const { return folder().getChildFile("Presets"); }
	std::vector<Entry> m_entries;
};

} // namespace xpander::presets
