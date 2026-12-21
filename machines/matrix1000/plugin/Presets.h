// UNIT 1000 (Transistor Labs fork): patches as data, the user's preset library, and SysEx files.
//
// A single patch is 134 bytes (owner's manual pp. 45-50; tools/common/patch.h). Its first 8 bytes are
// the name, 6-bit characters as the Matrix-6 shows them. On the wire: F0 10 06 <op> <n> <268 nybbles,
// low first> <7-bit sum> F7, op 01 (a patch for memory slot n of the current bank) or 0D (n = 0, the
// edit buffer).
#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>
#include <set>
#include <vector>

namespace matrix1000::presets {

using Patch = std::array<uint8_t, 134>;

// The 8-character name inside a patch, and a name written into one (upper case, 6-bit characters).
juce::String nameOf(const Patch &p);
void setName(Patch &p, const juce::String &name);

// A single-patch message: op 0x0D (edit buffer) or 0x01 (slot `number` of the current bank).
std::vector<uint8_t> sysex(const Patch &p, uint8_t op, uint8_t number);
// One message (F0 ... F7) as a patch, if it is a single-patch message (op 01 or 0D) with a good sum.
bool parse(const uint8_t *msg, size_t n, Patch &out, int *number = nullptr);
// Every single patch in a .syx file's bytes, in order.
std::vector<Patch> parseFile(const juce::MemoryBlock &data);

// The user's presets, one .syx file each (so they load on a real Matrix-1000 too), and an index with
// the long name, category and favourite flag; the unit's favourites and names, as last read.
class Library {
public:
	struct Entry {
		juce::String name, category;
		bool favourite = false;
		juce::File file;
		Patch patch{};
	};

	Library();
	static juce::File folder(); // .../Transistor Labs/UNIT 1000

	const std::vector<Entry> &entries() const { return m_entries; }
	int add(const juce::String &name, const juce::String &category, const Patch &patch); // index of the new entry
	void update(int index, const juce::String &name, const juce::String &category, bool favourite);
	void replacePatch(int index, const Patch &patch);
	void remove(int index);

	// The unit's 1000 patches as last read (names, data), and the favourites among them.
	std::array<juce::String, 1000> unitNames;
	std::array<Patch, 1000> unitPatches{};
	std::array<bool, 1000> unitKnown{};
	std::set<int> unitFavourites;
	void saveUnit();
	bool unitScanned() const;

	static const juce::StringArray &categories();

private:
	void load();
	void saveIndex();
	juce::File presetFolder() const { return folder().getChildFile("Presets"); }
	std::vector<Entry> m_entries;
};

} // namespace matrix1000::presets
