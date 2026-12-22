// xpanderedittest: plugin/EditParams.h alone, no ROMs. The table against the patch layout, and the
// matrix logic against a stand-in for the unit that follows Oberheim's MIDI specification.
#include "../../plugin/EditParams.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <set>

using namespace xpander::edit;

static int fails = 0;
static void check(bool ok, const char *what)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
	fails += !ok;
}

struct Unit {
	struct Slot {
		int source, mag = 0, sign = 0, q = 0;
	};
	std::map<int, std::vector<Slot>> dest;
	bool bad = false;
	void take(const Message &m)
	{
		int d = 0;
		while (d < kDests && (destPage(d).page != m[4] || destPage(d).sub != m[5]))
			++d;
		if (d == kDests) {
			bad = true;
			return;
		}
		auto &s = dest[d];
		const size_t slot = m[12];
		const int v = m[16];
		if (m[14] == Add) {
			bad |= s.size() >= size_t(kPerDest);
			s.push_back({v});
			return;
		}
		if (slot >= s.size()) {
			bad = true;
			return;
		}
		switch (m[14]) {
			case Delete: s.erase(s.begin() + long(slot)); break;
			case ChangeSource: s[slot].source = v; break;
			case SetValue: s[slot].mag = v; break;
			case SetSign: s[slot].sign = v; break;
			case SetQuantize: s[slot].q = v; break;
			default: bad = true;
		}
	}
	std::multiset<std::array<int, 4>> all() const
	{
		std::multiset<std::array<int, 4>> r;
		for (const auto &[d, l] : dest)
			for (const auto &s : l)
				r.insert({d, s.source, s.sign ? -s.mag : s.mag, s.q});
		return r;
	}
};

int main()
{
	std::set<std::string> ids;
	std::array<int, kPatchBytes> bits{};
	std::set<std::array<int, 3>> places;
	bool clash = false;
	for (const auto &p : params()) {
		ids.insert(p.id);
		clash |= !places.insert({p.page, p.sub, p.control}).second;
		auto &b = bits[size_t(p.byte)];
		const int m = p.mask != 0 ? p.mask : 0xff;
		clash |= (b & m) != 0;
		b |= m;
	}
	std::printf("     %d parameters\n", int(params().size()));
	check(ids.size() == params().size(), "every ID is its own");
	check(!clash, "no two parameters share a control or a bit");
	check(std::all_of(bits.begin(), bits.begin() + kMatrixByte, [](int b) { return b != 0; }), "every byte before the matrix has a parameter");
	const auto &det = params()[1];
	const auto e = pageEdit(det, -5);
	check(det.id == "vco1_detune" && e[12] == 0x09 && e[16] == 0x7b && e[17] == 1, "a negative value goes out as 8-bit two's complement");
	std::set<std::pair<int, int>> pages;
	for (int d = 0; d < kDests; ++d)
		pages.insert({destPage(d).page, destPage(d).sub});
	check(pages.size() == size_t(kDests), "every destination has its own page");

	std::mt19937 rng(1);
	auto roll = [&](int n) { return int(rng() % unsigned(n)); };
	Unit unit;
	Matrix mx;
	Rows want;
	bool same = true, silent = true;
	for (int step = 0; step < 20000; ++step) {
		auto &w = want[size_t(roll(kRows))];
		switch (roll(4)) {
			case 0: w.source = roll(4) == 0 ? kNoSource : roll(kNoSource); break;
			case 1: w.amount = roll(127) - 63; break;
			case 2: w.quantize = roll(2); break;
			default: w.dest = roll(5); break; // few, to run into the six
		}
		Message m;
		if (roll(3) == 0) { // stopped half way, as a moving knob does
			if (mx.next(want, m))
				unit.take(m);
			continue;
		}
		int guard = 0;
		while (mx.next(want, m) && ++guard < 500)
			unit.take(m);
		silent &= guard < 500;
		std::multiset<std::array<int, 4>> expect;
		for (int i = 0; i < kRows; ++i)
			if (want[size_t(i)].source != kNoSource && !mx.refused(want, i))
				expect.insert({want[size_t(i)].dest, want[size_t(i)].source, want[size_t(i)].amount, want[size_t(i)].quantize});
		same &= expect == unit.all();
	}
	check(!unit.bad, "20000 random matrix edits: every command names a slot the unit has");
	check(same, "and the unit ends with the rows the editor shows");
	check(silent, "and it goes quiet once they agree");
	return fails != 0;
}
