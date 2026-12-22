// UNIT XP (Transistor Labs fork): every sound parameter of an Xpander single patch, and the unit's
// own SysEx for editing them (Oberheim's MIDI specification, Appendix B):
//   page select        F0 10 02 0B <page> <subpage> F7
//   page edit          F0 10 02 0A 00 <control> 00 00 00 <value low 7> <value bit 7> F7
//   modulation edit    F0 10 02 0F 00 <slot> 00 <action> 00 <value low 7> <value bit 7> F7
// An edit acts on the page that is open, so each goes out behind its page select.
// The patch is 196 bytes (as its dump carries them). Control numbers and flag bits were checked
// against XplorerEditor (xplorer2716, AGPL-3.0). No JUCE here: tools/edittest tests it alone.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace xpander::edit {

constexpr int kPatchBytes = 196;
using Patch = std::array<uint8_t, kPatchBytes>;

struct Param {
	std::string id, name;
	int page, sub, control; // where the unit edits it
	int byte;               // in the patch
	int min, max;
	const char *const *choices = nullptr; // null: a number, or a switch (mask != 0)
	int mask = 0;                         // a switch: its bit of the byte
};

// The names are today's, not the unit's own: its LEV 1 is the pitch bend, LEV 2 the mod wheel, PRES the
// aftertouch, LAG the glide (checked on the firmware). The IDs keep the unit's.
inline const char *const kFilterMode[] = {"LOW 6 dB", "LOW 12 dB", "LOW 18 dB", "LOW 24 dB", "HIGH 6 dB", "HIGH 12 dB", "HIGH 18 dB",
                                          "BAND 2-POLE", "BAND 4-POLE", "NOTCH", "PHASER", "HIGH 12+LOW 6", "HIGH 18+LOW 6",
                                          "NOTCH+LOW 6", "PHASER+LOW 6", nullptr};
inline const char *const kFmDest[] = {"VCO 1", "VCF", nullptr};
inline const char *const kLfoWave[] = {"TRI", "UP SAW", "DN SAW", "SQUARE", "RANDOM", "NOISE", "SAMPLE", nullptr};
inline const char *const kRetrig[] = {"OFF", "SINGLE", "MULTI", "EXT TRIG", nullptr};
inline const char *const kLfoSource[] = {"LFO 1", "LFO 2", "LFO 3", "LFO 4", "LFO 5", "VIBRATO", nullptr};
constexpr int kNoSource = 27;
#define UXP_SOURCES "KEYBOARD", "GLIDE", "VELOCITY", "REL VELOCITY", "AFTERTOUCH", "TRACK 1", "TRACK 2", "TRACK 3", "RAMP 1", "RAMP 2", \
	"RAMP 3", "RAMP 4", "ENV 1", "ENV 2", "ENV 3", "ENV 4", "ENV 5", "PEDAL 1", "PEDAL 2", "LFO 1", "LFO 2", "LFO 3", "LFO 4", \
	"LFO 5", "VIBRATO", "BEND", "MOD WHEEL"
inline const char *const kSource[] = {UXP_SOURCES, nullptr};
inline const char *const kModSource[] = {UXP_SOURCES, "OFF", nullptr};
#undef UXP_SOURCES
constexpr int kDests = 47;
inline const char *const kDest[] = {
	"VCO 1 FREQ", "VCO 1 PW", "VCO 1 VOL", "VCO 2 FREQ", "VCO 2 PW", "VCO 2 VOL", "VCF FREQ", "VCF RES", "VCA 1 VOL", "VCA 2 VOL",
	"LFO 1 SPEED", "LFO 1 AMP", "LFO 2 SPEED", "LFO 2 AMP", "LFO 3 SPEED", "LFO 3 AMP", "LFO 4 SPEED", "LFO 4 AMP", "LFO 5 SPEED", "LFO 5 AMP",
	"ENV 1 DELAY", "ENV 1 ATTACK", "ENV 1 DECAY", "ENV 1 RELEASE", "ENV 1 AMP", "ENV 2 DELAY", "ENV 2 ATTACK", "ENV 2 DECAY", "ENV 2 RELEASE", "ENV 2 AMP",
	"ENV 3 DELAY", "ENV 3 ATTACK", "ENV 3 DECAY", "ENV 3 RELEASE", "ENV 3 AMP", "ENV 4 DELAY", "ENV 4 ATTACK", "ENV 4 DECAY", "ENV 4 RELEASE", "ENV 4 AMP",
	"ENV 5 DELAY", "ENV 5 ATTACK", "ENV 5 DECAY", "ENV 5 RELEASE", "ENV 5 AMP", "FM AMOUNT", "GLIDE TIME",
	nullptr};

struct PageSub {
	int page, sub;
};
// The page that holds a destination's modulation slots.
inline PageSub destPage(int d)
{
	if (d < 6)
		return {0x20 + d / 3, std::array<int, 3>{2, 5, 7}[size_t(d % 3)]};
	if (d < 10)
		return {0x22, std::array<int, 4>{2, 3, 6, 7}[size_t(d - 6)]};
	if (d < 20)
		return {0x30 + (d - 10) / 2, (d - 10) % 2 == 0 ? 2 : 7};
	if (d < 45)
		return {0x28 + (d - 20) / 5, std::array<int, 5>{2, 3, 4, 6, 7}[size_t((d - 20) % 5)]};
	return {0x23, d == 45 ? 2 : 6};
}

inline const std::vector<Param> &params()
{
	static const std::vector<Param> list = [] {
		std::vector<Param> l;
		std::string pre, title;
		int page = 0, base = 0;
		auto num = [&](const char *id, const char *name, int control, int byte, int max, const char *const *c = nullptr, int min = 0, int sub = 0) {
			l.push_back({pre + id, title + name, page, sub, control, base + byte, min, max, c, 0});
		};
		auto sw = [&](const char *id, const char *name, int control, int byte, int mask) {
			l.push_back({pre + id, title + name, page, 1, control, base + byte, 0, 1, nullptr, mask});
		};
		auto group = [&](const std::string &i, const std::string &t, int p, int b) { pre = i + "_", title = t + " ", page = p, base = b; };
		auto mods = [&](int byte) {
			sw("keyb", "KEYS", 1, byte, 1), sw("lag", "GLIDE", 2, byte, 2), sw("lev1", "BEND", 3, byte, 4), sw("vib", "VIBRATO", 4, byte, 8);
		};
		for (int n = 1; n <= 2; ++n) {
			const auto s = std::to_string(n);
			group("vco" + s, "VCO " + s, 0x1f + n, 6 * (n - 1));
			num("freq", "FREQ", 0x08, 0, 63), num("detune", "DETUNE", 0x09, 1, 31, nullptr, -31);
			num("pw", "PW", 0x0b, 2, 63), num("vol", "VOL", 0x0d, 3, 63);
			sw("tri", "TRI", 0x09, 5, 1), sw("saw", "SAW", 0x0a, 5, 2), sw("pulse", "PULSE", 0x0b, 5, 4);
			if (n == 2)
				sw("noise", "NOISE", 0x0c, 5, 16);
			mods(4);
			if (n == 2)
				sw("sync", "SYNC", 0x05, 5, 8);
		}
		group("vcf", "VCF", 0x22, 12);
		num("freq", "FREQ", 0x08, 0, 127), num("res", "RES", 0x09, 1, 63), num("mode", "MODE", 0x0a, 2, 14, kFilterMode);
		num("vca1", "VCA 1", 0x0c, 3, 63), num("vca2", "VCA 2", 0x0d, 4, 63);
		mods(5);
		group("fm", "FM", 0x23, 18);
		num("amp", "AMOUNT", 0x08, 0, 63), num("dest", "TO", 0x09, 1, 1, kFmDest);
		group("lag", "GLIDE", 0x23, 18);
		num("in", "INPUT", 0x0b, 2, 26, kSource), num("rate", "TIME", 0x0c, 3, 63);
		sw("legato", "LEGATO", 0x03, 4, 4), sw("expo", "EXPO", 0x08, 4, 2), sw("equal", "EQUAL TIME", 0x0b, 4, 1);
		for (int n = 1; n <= 5; ++n) {
			const auto s = std::to_string(n);
			group("lfo" + s, "LFO " + s, 0x2f + n, 23 + 7 * (n - 1));
			num("speed", "SPEED", 0x08, 0, 63), num("amp", "AMP", 0x0d, 6, 63), num("wave", "WAVE", 0x09, 3, 6, kLfoWave);
			num("sample", "SAMPLE FROM", 0x0a, 5, 26, kSource), num("retrig", "RESTART", 0x1a, 1, 3, kRetrig, 0, 1);
			num("point", "START POINT", 0x0b, 4, 63);
			sw("lag", "SMOOTH", 0x00, 2, 1);
		}
		for (int n = 1; n <= 5; ++n) {
			const auto s = std::to_string(n);
			group("env" + s, "ENV " + s, 0x27 + n, 58 + 8 * (n - 1));
			num("delay", "DELAY", 0x08, 2, 63), num("att", "ATTACK", 0x09, 3, 63), num("dec", "DECAY", 0x0a, 4, 63);
			num("sus", "SUSTAIN", 0x0b, 5, 63), num("rel", "RELEASE", 0x0c, 6, 63), num("amp", "AMP", 0x0d, 7, 63);
			sw("reset", "RESET", 0x01, 0, 1), sw("free", "FREE RUN", 0x02, 0, 0x80), sw("dadr", "NO SUSTAIN", 0x03, 0, 0x40);
			sw("multi", "MULTI", 0x09, 0, 4), sw("ext", "EXT TRIG", 0x0a, 0, 0x10), sw("lfo", "LFO TRIG", 0x0b, 0, 0x20);
			sw("gated", "GATED", 0x0d, 0, 8);
			num("lfosrc", "LFO SOURCE", 0x0c, 1, 5, kLfoSource, 0, 1);
		}
		for (int n = 1; n <= 3; ++n) {
			const auto s = std::to_string(n);
			group("trk" + s, "TRACK " + s, 0x37 + n, 98 + 6 * (n - 1));
			num("in", "INPUT", 0x08, 0, 26, kSource);
			for (int p = 1; p <= 5; ++p)
				num(("p" + std::to_string(p)).c_str(), ("POINT " + std::to_string(p)).c_str(), 0x08 + p, p, 63);
		}
		for (int n = 1; n <= 4; ++n) {
			const auto s = std::to_string(n);
			group("rmp" + s, "RAMP " + s, 0x3f + n, 116 + 3 * (n - 1));
			num("rate", "TIME", 0x09, 0, 63), num("lfosrc", "LFO SOURCE", 0x0c, 2, 5, kLfoSource, 0, 1);
			sw("multi", "MULTI", 0x09, 1, 1), sw("ext", "EXT TRIG", 0x0a, 1, 2), sw("lfo", "LFO TRIG", 0x0b, 1, 4), sw("gated", "GATED", 0x0d, 1, 8);
		}
		return l;
	}();
	return list;
}

// The voices' pan in SINGLE mode: not in the patch but the unit's own (MASTER PAGE, PAN), one byte a
// voice. DIR: out of the mix, only at the voice's own output.
constexpr int kVoices = 6, kPanPage = 0x61, kPanMid = 3;
inline const char *const kPan[] = {"LEFT", "LF2", "LF1", "MID", "RT1", "RT2", "RIGHT", "DIR", nullptr};
using Pans = std::array<uint8_t, kVoices>;
inline const std::vector<Param> &pans()
{
	static const std::vector<Param> list = [] {
		std::vector<Param> l;
		for (int v = 0; v < kVoices; ++v)
			l.push_back({"pan" + std::to_string(v + 1), "VOICE " + std::to_string(v + 1) + " PAN", kPanPage, 0, 0x08 + v, v, 0, 7, kPan, 0});
		return l;
	}();
	return list;
}

constexpr int kMatrixByte = 128, kNameByte = 188, kRows = 20, kPerDest = 6;

// A page select and the edit behind it: what one change puts on the wire.
using Message = std::array<uint8_t, 19>;

inline Message pageEdit(const Param &p, int value)
{
	return {0xf0, 0x10, 0x02, 0x0b, uint8_t(p.page), uint8_t(p.sub), 0xf7,
	        0xf0, 0x10, 0x02, 0x0a, 0x00, uint8_t(p.control), 0x00, 0x00, 0x00, uint8_t(value & 0x7f), uint8_t((value >> 7) & 1), 0xf7};
}

enum Action { Add = 0, Delete = 1, ChangeSource = 2, SetValue = 3, SetQuantize = 5, SetSign = 7 };
inline Message modEdit(int dest, int slot, Action a, int value)
{
	const auto p = destPage(dest);
	return {0xf0, 0x10, 0x02, 0x0b, uint8_t(p.page), uint8_t(p.sub), 0xf7,
	        0xf0, 0x10, 0x02, 0x0f, 0x00, uint8_t(slot), 0x00, uint8_t(a), 0x00, uint8_t(value & 0x7f), uint8_t((value >> 7) & 1), 0xf7};
}

inline int valueOf(const Patch &b, const Param &p)
{
	const int v = b[size_t(p.byte)];
	if (p.mask != 0)
		return (v & p.mask) != 0;
	const int s = p.min < 0 ? int(int8_t(v)) : v;
	return s < p.min ? p.min : s > p.max ? p.max : s;
}

struct Row {
	int source = kNoSource, amount = 0, quantize = 0, dest = 0;
	bool operator==(const Row &o) const { return source == o.source && amount == o.amount && quantize == o.quantize && dest == o.dest; }
};
using Rows = std::array<Row, kRows>;

inline Rows rowsOf(const Patch &b)
{
	Rows r;
	for (int i = 0; i < kRows; ++i) {
		const auto *e = &b[size_t(kMatrixByte + 3 * i)];
		if (e[0] >= kNoSource || e[2] >= kDests)
			continue; // free: 1F xx 3F, or FF 00 FF after a delete
		const int mag = e[1] & 0x3f;
		r[size_t(i)] = {e[0], (e[1] & 0x40) ? -mag : mag, e[1] >> 7, e[2]};
	}
	return r;
}

inline std::string nameOf(const Patch &b) { return {b.begin() + kNameByte, b.end()}; }

// The 20 rows of the editor's matrix over the unit's own scheme: each destination's page has up to
// six slots, numbered in the order they were added; a delete closes the gap. An entry holds a slot as
// long as its destination is one, even with no source (some factory patches have those), and a few
// patches have more than six on a destination, of which the unit only reaches six. (All measured on
// main software 1.2.) next() gives the one
// command that takes the unit a step nearer to the wanted rows, so a moving knob never queues up
// values it has already left. No allocation: it runs on the audio thread.
class Matrix {
public:
	void setUnit(const Patch &patch)
	{
		const auto rows = rowsOf(patch);
		for (int i = 0; i < kRows; ++i) {
			auto &h = m_has[size_t(i)];
			const int dest = patch[size_t(kMatrixByte + 3 * i + 2)];
			h.on = dest < kDests;
			h.row = rows[size_t(i)];
			if (h.on)
				h.row.dest = dest;
			h.sign = h.row.amount < 0;
			h.mag = h.row.amount < 0 ? -h.row.amount : h.row.amount;
			h.slot = 0;
			for (int k = 0; k < i && h.on; ++k)
				h.slot += m_has[size_t(k)].on && m_has[size_t(k)].row.dest == h.row.dest;
		}
	}
	bool next(const Rows &want, Message &out)
	{
		// Deletes first: they free slots.
		for (int i = 0; i < kRows; ++i) {
			auto &h = m_has[size_t(i)];
			const auto &w = want[size_t(i)];
			if (!h.on || h.slot >= kPerDest || (w.source != kNoSource && w.dest == h.row.dest))
				continue;
			out = modEdit(h.row.dest, h.slot, Delete, 0);
			h.on = false;
			for (auto &o : m_has)
				if (o.on && o.row.dest == h.row.dest && o.slot > h.slot)
					--o.slot;
			return true;
		}
		for (int i = 0; i < kRows; ++i) {
			auto &h = m_has[size_t(i)];
			const auto &w = want[size_t(i)];
			if (w.source == kNoSource)
				continue;
			if (!h.on) {
				const int n = used(w.dest);
				if (n >= kPerDest)
					continue; // the unit takes six per destination
				h.on = true;
				h.slot = n;
				h.row = w;
				h.row.quantize = h.mag = h.sign = -1; // not known: all three follow
				out = modEdit(w.dest, 0, Add, w.source);
				return true;
			}
			if (h.slot >= kPerDest || h.row.dest != w.dest)
				continue; // out of the unit's reach until one before it goes
			if (h.row.source != w.source) {
				h.row.source = w.source;
				out = modEdit(w.dest, h.slot, ChangeSource, w.source);
				return true;
			}
			const int mag = w.amount < 0 ? -w.amount : w.amount, sign = w.amount < 0;
			// The sign of a zero says nothing, unless it isn't known.
			if (h.sign != sign && (mag != 0 || h.sign < 0)) {
				h.sign = sign;
				out = modEdit(w.dest, h.slot, SetSign, sign);
				return true;
			}
			if (h.mag != mag) {
				h.mag = mag;
				out = modEdit(w.dest, h.slot, SetValue, mag);
				return true;
			}
			if (h.row.quantize != w.quantize) {
				h.row.quantize = w.quantize;
				out = modEdit(w.dest, h.slot, SetQuantize, w.quantize);
				return true;
			}
		}
		return false;
	}
	// A row the unit can't take as wanted: its destination has its six.
	bool refused(const Rows &want, int i) const
	{
		const auto &h = m_has[size_t(i)];
		const auto &w = want[size_t(i)];
		if (h.on)
			return h.slot >= kPerDest && !(h.row == w);
		return w.source != kNoSource && used(w.dest) >= kPerDest;
	}
	// Whether the patch holds the rows this believes the unit has, in any order: the unit closes the
	// gaps in its list, the editor's rows stay where they are.
	bool agrees(const Patch &patch) const
	{
		const auto rows = rowsOf(patch);
		std::array<bool, kRows> taken{};
		int left = 0;
		for (const auto &r : rows)
			left += r.source != kNoSource;
		for (const auto &h : m_has) {
			if (!h.on || h.row.source == kNoSource)
				continue;
			bool found = false;
			for (size_t k = 0; k < size_t(kRows) && !found; ++k)
				if (!taken[k] && rows[k].source == h.row.source && rows[k].dest == h.row.dest && rows[k].quantize == h.row.quantize &&
				    (rows[k].amount < 0 ? -rows[k].amount : rows[k].amount) == h.mag && (h.mag == 0 || (rows[k].amount < 0) == (h.sign == 1)))
					found = taken[k] = true;
			if (!found)
				return false;
			--left;
		}
		return left == 0;
	}

private:
	struct Has {
		bool on = false;
		int slot = 0, sign = 0, mag = 0;
		Row row;
	};
	int used(int dest) const
	{
		int n = 0;
		for (const auto &h : m_has)
			n += h.on && h.row.dest == dest;
		return n;
	}
	std::array<Has, kRows> m_has;
};

} // namespace xpander::edit
