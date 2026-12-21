#include "Presets.h"

namespace matrix1000::presets {

juce::String nameOf(const Patch &p)
{
	juce::String s;
	for (int i = 0; i < 8; ++i) {
		const int c = p[size_t(i)] & 0x3f;
		s << juce::String::charToString(juce::juce_wchar(c < 32 ? c + 64 : c));
	}
	return s.trimEnd();
}

void setName(Patch &p, const juce::String &name)
{
	const auto up = name.toUpperCase();
	for (int i = 0; i < 8; ++i) {
		juce::juce_wchar c = i < up.length() ? up[i] : ' ';
		if (c < 32 || c > 95)
			c = ' ';
		p[size_t(i)] = uint8_t(c & 0x3f);
	}
}

std::vector<uint8_t> sysex(const Patch &p, uint8_t op, uint8_t number)
{
	std::vector<uint8_t> s{0xf0, 0x10, 0x06, op, number};
	int sum = 0;
	for (const auto v : p) {
		s.push_back(uint8_t(v & 0x0f));
		s.push_back(uint8_t(v >> 4));
		sum += v;
	}
	s.push_back(uint8_t(sum & 0x7f));
	s.push_back(0xf7);
	return s;
}

bool parse(const uint8_t *msg, size_t n, Patch &out, int *number)
{
	if (n != 275 || msg[0] != 0xf0 || msg[1] != 0x10 || msg[2] != 0x06 || (msg[3] != 0x01 && msg[3] != 0x0d) || msg[274] != 0xf7)
		return false;
	Patch b{};
	int sum = 0;
	for (size_t i = 0; i < b.size(); ++i) {
		b[i] = uint8_t((msg[5 + 2 * i] & 0x0f) | ((msg[6 + 2 * i] & 0x0f) << 4));
		sum += b[i];
	}
	if ((sum & 0x7f) != msg[273])
		return false;
	out = b;
	if (number != nullptr)
		*number = msg[4];
	return true;
}

std::vector<Patch> parseFile(const juce::MemoryBlock &data)
{
	std::vector<Patch> out;
	const auto *d = static_cast<const uint8_t *>(data.getData());
	const size_t n = data.getSize();
	for (size_t i = 0; i < n; ++i) {
		if (d[i] != 0xf0)
			continue;
		size_t j = i + 1;
		while (j < n && d[j] != 0xf7)
			++j;
		if (j >= n)
			break;
		Patch p;
		if (parse(d + i, j - i + 1, p))
			out.push_back(p);
		i = j;
	}
	return out;
}

// ---------------------------------------------------------------- the library

Library::Library() { load(); }

juce::File Library::folder()
{
	return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
	    .getChildFile("Application Support")
#endif
	    .getChildFile("Transistor Labs")
	    .getChildFile("UNIT 1000");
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
	// The unit's patches as last read.
	juce::MemoryBlock scan;
	if (folder().getChildFile("unit-scan.bin").loadFileAsData(scan) && scan.getSize() == 1000 * (134 + 1)) {
		const auto *d = static_cast<const uint8_t *>(scan.getData());
		for (int i = 0; i < 1000; ++i) {
			unitKnown[size_t(i)] = d[i * 135] != 0;
			std::copy(d + i * 135 + 1, d + i * 135 + 135, unitPatches[size_t(i)].begin());
			if (unitKnown[size_t(i)])
				unitNames[size_t(i)] = nameOf(unitPatches[size_t(i)]);
		}
	}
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

void Library::saveUnit()
{
	juce::MemoryBlock mb;
	for (int i = 0; i < 1000; ++i) {
		const uint8_t k = unitKnown[size_t(i)] ? 1 : 0;
		mb.append(&k, 1);
		mb.append(unitPatches[size_t(i)].data(), 134);
	}
	folder().createDirectory();
	folder().getChildFile("unit-scan.bin").replaceWithData(mb.getData(), mb.getSize());
	saveIndex();
}

bool Library::unitScanned() const
{
	for (const auto k : unitKnown)
		if (k)
			return true;
	return false;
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
	const auto bytes = sysex(patch, 0x0d, 0);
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
	const auto bytes = sysex(patch, 0x0d, 0);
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

} // namespace matrix1000::presets
