#include "Presets.h"

namespace xpander::presets {

juce::String nameOf(const Patch &p)
{
	juce::String s;
	for (int i = 0; i < 8; ++i) {
		const int c = p[size_t(edit::kNameByte + i)];
		s << juce::String::charToString(juce::juce_wchar(c >= 0x20 && c < 0x60 ? c : ' '));
	}
	return s.trim();
}

void setName(Patch &p, const juce::String &name)
{
	const auto up = name.toUpperCase();
	for (int i = 0; i < 8; ++i) {
		const juce::juce_wchar c = i < up.length() ? up[i] : ' ';
		p[size_t(edit::kNameByte + i)] = uint8_t(c >= 0x20 && c < 0x60 ? c : ' ');
	}
}

std::vector<uint8_t> sysex(const Patch &p, int program)
{
	std::vector<uint8_t> s{0xf0, 0x10, 0x02, 0x01, 0x00, uint8_t(program)};
	for (const auto v : p) {
		s.push_back(uint8_t(v & 0x7f));
		s.push_back(uint8_t(v >> 7));
	}
	s.push_back(0xf7);
	return s;
}

std::vector<Patch> parseFile(const juce::MemoryBlock &data)
{
	std::vector<Patch> out;
	const auto *d = static_cast<const uint8_t *>(data.getData());
	constexpr size_t size = 7 + 2 * size_t(edit::kPatchBytes);
	for (size_t i = 0; i + size <= data.getSize(); ++i) {
		// 02: Xpander and Matrix-12 single patches alike
		if (d[i] != 0xf0 || d[i + 1] != 0x10 || d[i + 2] != 0x02 || d[i + 3] != 0x01 || d[i + 4] != 0x00 || d[i + size - 1] != 0xf7)
			continue;
		Patch p;
		for (size_t k = 0; k < p.size(); ++k)
			p[k] = uint8_t((d[i + 6 + 2 * k] & 0x7f) | (d[i + 7 + 2 * k] & 1) << 7);
		out.push_back(p);
		i += size - 1;
	}
	return out;
}

juce::File Library::folder()
{
	return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
	    .getChildFile("Application Support")
#endif
	    .getChildFile("Transistor Labs")
	    .getChildFile("UNIT XP");
}

const juce::StringArray &Library::categories()
{
	static const juce::StringArray c{"", "Bass", "Lead", "Pad", "Keys", "Brass", "Strings", "Pluck", "FX", "Sequence", "Other"};
	return c;
}

void Library::load()
{
	presetFolder().createDirectory();
	m_entries.clear();
	const auto json = juce::JSON::parse(folder().getChildFile("library.json"));
	if (auto *arr = json["presets"].getArray())
		for (const auto &v : *arr) {
			Entry e;
			e.name = v["name"].toString();
			e.category = v["category"].toString();
			e.favourite = bool(v["favourite"]);
			e.file = presetFolder().getChildFile(v["file"].toString());
			juce::MemoryBlock mb;
			if (!e.file.loadFileAsData(mb))
				continue;
			const auto patches = parseFile(mb);
			if (patches.empty())
				continue;
			e.patch = patches.front();
			m_entries.push_back(e);
		}
	if (auto *favs = json["unitFavourites"].getArray())
		for (const auto &v : *favs)
			unitFavourites.insert(int(v));
}

void Library::saveIndex()
{
	juce::Array<juce::var> arr;
	for (const auto &e : m_entries) {
		auto *o = new juce::DynamicObject();
		o->setProperty("name", e.name);
		o->setProperty("category", e.category);
		o->setProperty("favourite", e.favourite);
		o->setProperty("file", e.file.getFileName());
		arr.add(juce::var(o));
	}
	juce::Array<juce::var> favs;
	for (const auto f : unitFavourites)
		favs.add(f);
	auto *root = new juce::DynamicObject();
	root->setProperty("presets", arr);
	root->setProperty("unitFavourites", favs);
	folder().getChildFile("library.json").replaceWithText(juce::JSON::toString(juce::var(root)));
}

int Library::add(const juce::String &name, const juce::String &category, const Patch &patch)
{
	Entry e;
	e.name = name.isNotEmpty() ? name : nameOf(patch);
	e.category = category;
	e.patch = patch;
	auto base = juce::File::createLegalFileName(e.name).trim();
	if (base.isEmpty())
		base = "Preset";
	e.file = presetFolder().getNonexistentChildFile(base, ".syx", false);
	const auto bytes = sysex(patch, 0);
	e.file.replaceWithData(bytes.data(), bytes.size());
	m_entries.push_back(e);
	saveIndex();
	return int(m_entries.size()) - 1;
}

void Library::update(int index, const juce::String &name, const juce::String &category, bool favourite)
{
	if (index < 0 || index >= int(m_entries.size()))
		return;
	auto &e = m_entries[size_t(index)];
	e.name = name;
	e.category = category;
	e.favourite = favourite;
	saveIndex();
}

void Library::replacePatch(int index, const Patch &patch)
{
	if (index < 0 || index >= int(m_entries.size()))
		return;
	auto &e = m_entries[size_t(index)];
	e.patch = patch;
	const auto bytes = sysex(patch, 0);
	e.file.replaceWithData(bytes.data(), bytes.size());
	saveIndex();
}

void Library::remove(int index)
{
	if (index < 0 || index >= int(m_entries.size()))
		return;
	m_entries[size_t(index)].file.deleteFile();
	m_entries.erase(m_entries.begin() + index);
	saveIndex();
}

} // namespace xpander::presets
