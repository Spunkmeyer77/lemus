// xpanderunittest [dir]: UNIT XP's editor through the plugin, on the real firmware (ROMs from the
// private folder): the knobs follow the patch, every parameter and the matrix reach the edit buffer,
// CCs, presets, RANDOM, the session, notes meanwhile. With a dir, PNGs of the pages.
#include "PluginEditor.h"

#include <cstdio>

using namespace xpander;

static int fails = 0;
static void check(bool ok, const juce::String &what)
{
	std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
	std::fflush(stdout);
	fails += !ok;
}
static juce::MemoryBlock rom(const char *n)
{
	juce::MemoryBlock b;
	juce::File(XPANDER_ROM_DIR).getChildFile(n).loadFileAsData(b);
	return b;
}
struct Rig {
	juce::MemoryBlock r[6] = {rom("exp1.2-0.u8"), rom("exp1.2-1.u7"), rom("exp1.2-2.u6"), rom("exp1.2-3.u5"), rom("ca1.4-0.u912"), rom("ca1.4-1.u914")};
	juce::MemoryBlock bank = rom("FACTORY1.SYX");
	XpanderProcessor p;
	int block;
	double slowest = 0;
	explicit Rig(int b = 256) : p({&r[0], &r[1], &r[2], &r[3]}, {&r[4], &r[5]}, {}, &bank), block(b)
	{
		p.setRateAndBufferSizeDetails(48000, block);
		p.prepareToPlay(48000, block);
		p.waitForWarmUp();
		run(0.5);
	}
	// Audio in real time's order with the message thread's timers; returns the peak.
	float run(double seconds, std::vector<juce::MidiMessage> at = {})
	{
		juce::AudioBuffer<float> buf(2, block);
		float peak = 0;
		for (int b = 0; b < int(seconds * 48000 / block) + 1; ++b) {
			juce::MidiBuffer midi;
			for (const auto &m : at)
				midi.addEvent(m, 0);
			at.clear();
			buf.clear();
			p.processBlock(buf, midi);
			for (const auto e : midi)
				out.push_back(e.getMessage());
			peak = std::max(peak, buf.getMagnitude(0, block));
			// The emulation runs faster than real time here; its clocks are the computer's.
			juce::MessageManager::getInstance()->runDispatchLoopUntil(juce::jmax(1, block / 48));
		}
		return peak;
	}
	std::vector<juce::MidiMessage> out;
	edit::Patch buffer() { edit::Patch b; const auto m = p.ram(); std::copy_n(m.begin() + fw::kEditBuffer, 196, b.begin()); return b; }
	void set(const juce::String &id, int v)
	{
		auto *q = p.params().getParameter(id);
		q->setValueNotifyingHost(q->convertTo0to1(float(v)));
	}
	int get(const juce::String &id) { return juce::roundToInt(p.params().getRawParameterValue(id)->load()); }
	// the parameters that don't show what the unit has
	int wrong()
	{
		const auto b = buffer();
		int n = 0;
		for (const auto &q : edit::params())
			if (get(q.id) != edit::valueOf(b, q)) {
				if (n++ < 5)
					std::printf("     %s shows %d, the unit has %d\n", q.id.c_str(), get(q.id), edit::valueOf(b, q));
			}
		return n;
	}
	std::multiset<std::array<int, 4>> rows(bool knobs)
	{
		std::multiset<std::array<int, 4>> s;
		const auto u = edit::rowsOf(buffer());
		for (int i = 0; i < edit::kRows; ++i) {
			const auto n = "mod" + juce::String(i + 1);
			const edit::Row w = knobs ? edit::Row{get(n + "_src"), get(n + "_amt"), get(n + "_qnt"), get(n + "_dst")} : u[size_t(i)];
			if (w.source != edit::kNoSource)
				s.insert({w.dest, w.source, w.amount, w.quantize});
		}
		return s;
	}
};
static void save(juce::Component &c, const juce::File &f, float scale)
{
	const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
	f.deleteFile();
	juce::FileOutputStream o(f);
	juce::PNGImageFormat().writeImageToStream(img, o);
}

int main(int argc, char **argv)
{
	juce::ScopedJuceInitialiser_GUI gui;
	const auto factory = presets::parseFile(rom("FACTORY1.SYX"));
	Rig a;
	check(a.p.romsLoaded() && factory.size() == 100, "the ROMs and the 100 factory patches");
	check(a.p.patchName() == "SYNCOM 8" && a.wrong() == 0 && a.rows(true) == a.rows(false), "at the start the knobs show patch 00, " + a.p.patchName());

	a.run(0.5, {juce::MidiMessage::programChange(1, 42)});
	check(a.buffer() == factory[42] && a.wrong() == 0 && a.p.patchName() == presets::nameOf(factory[42]), "a program change: the knobs follow, " + a.p.patchName());

	juce::Random r(3);
	const auto clean = a.p.ram();
	auto intact = [&](const std::vector<uint8_t> &was) { const auto n = a.p.ram(); return std::equal(was.begin(), was.begin() + 13000, n.begin()) && std::equal(was.begin() + fw::kNames, was.begin() + fw::kNames + 600, n.begin() + fw::kNames); };
	a.p.selectUnitPatch(0);
	a.run(0.4);
	check(a.buffer() == factory[0], "a unit patch selected from the browser");
	for (const auto &q : edit::params())
		a.set(q.id, q.min + r.nextInt(q.max - q.min + 1));
	std::map<juce::String, int> want;
	for (const auto &q : edit::params())
		want[q.id] = a.get(q.id);
	int blocks = 0;
	auto landed = [&] { const auto b = a.buffer(); int n = 0; for (const auto &q : edit::params()) n += edit::valueOf(b, q) != want[q.id]; return n; };
	while (landed() > 0 && blocks < 4000)
		a.run(0.05), blocks += 10;
	a.run(0.4);
	check(landed() == 0, "all 187 parameters moved at once reach the unit (" + juce::String(double(blocks) * 0.005, 1) + " s)");
	check(a.wrong() == 0, "and the knobs stay where they were put");

	a.p.selectUnitPatch(7);
	a.run(0.4);
	for (int i = 0; i < 14; ++i) {
		const auto n = "mod" + juce::String(1 + r.nextInt(20));
		a.set(n + "_src", r.nextInt(27)), a.set(n + "_dst", r.nextInt(47)), a.set(n + "_amt", r.nextInt(127) - 63), a.set(n + "_qnt", r.nextInt(2));
	}
	const auto rows = a.rows(true);
	double took = 0;
	while (a.rows(false) != rows && took < 8)
		a.run(0.1), took += 0.1;
	a.run(0.3);
	if (a.rows(false) != rows)
		for (bool k : {true, false}) {
			std::printf("     %s", k ? "shown" : "unit ");
			for (const auto &w : k ? rows : a.rows(false))
				std::printf(" %s<%s %d %d,", edit::kDest[w[0]], edit::kModSource[w[1]], w[2], w[3]);
			std::puts("");
		}
	check(a.rows(false) == rows && a.rows(true) == rows, "matrix rows edited at once: " + juce::String(int(rows.size())) + " in the unit as shown (" + juce::String(took, 1) + " s)");
	a.set("mod3_src", edit::kNoSource);
	a.set("mod18_src", 24);
	a.set("mod18_dst", 6);
	a.run(1.0);
	check(a.rows(false) == a.rows(true) && a.get("mod3_src") == edit::kNoSource && a.get("mod18_src") == 24, "a row deleted, one added: the others stay in their places");

	check(intact(clean), "after all those edits the unit's 100 programs are as they were");

	// A sweep by CC under a chord.
	a.p.selectUnitPatch(1);
	a.run(0.4);
	a.run(0.1, {juce::MidiMessage::noteOn(1, 48, juce::uint8(100)), juce::MidiMessage::noteOn(1, 55, juce::uint8(100)), juce::MidiMessage::noteOn(1, 60, juce::uint8(100))});
	std::set<int> seen;
	for (int v = 0; v < 128; ++v)
		a.run(0.01, {juce::MidiMessage::controllerEvent(1, 74, v)}), seen.insert(a.buffer()[12]);
	a.run(0.3);
	check(a.buffer()[12] == 127 && a.get("vcf_freq") == 127, "CC 74 sweeps VCF FREQ to the top, " + juce::String(int(seen.size())) + " steps in 1.3 s");
	a.p.learn("vcf_res");
	a.run(0.1, {juce::MidiMessage::controllerEvent(1, 20, 5)});
	a.run(0.4, {juce::MidiMessage::controllerEvent(1, 20, 64)});
	check(a.p.ccOf("vcf_res") == 20 && a.buffer()[13] == 32, "MIDI learn takes CC 20 for RES");
	a.run(1.0, {juce::MidiMessage::allNotesOff(1), juce::MidiMessage::noteOff(1, 48), juce::MidiMessage::noteOff(1, 55), juce::MidiMessage::noteOff(1, 60)});

	// Heard, on a note already held: FREQ, VCO 1's VOL, a new route in the matrix.
	auto level = [&](double hi) { // of the sound above `hi`, 0: all of it
		juce::AudioBuffer<float> buf(2, 256);
		double e = 0, lp[4] = {};
		const double k = hi > 0 ? 1 - std::exp(-2 * juce::MathConstants<double>::pi * hi / 48000) : 0;
		for (int b = 0; b < 60; ++b) {
			juce::MidiBuffer none;
			buf.clear();
			a.p.processBlock(buf, none);
			for (int i = 0; i < 256; ++i) {
				double x = buf.getSample(0, i);
				if (hi > 0) // 24 dB an octave
					for (auto &z : lp)
						z += (x - z) * k, x -= z;
				e += x * x;
			}
		}
		return 10 * std::log10(e / (60 * 256) + 1e-12);
	};
	auto plain = factory[0]; // one saw through an open filter, the VCAs open by gate
	for (int i = 0; i < edit::kRows; ++i)
		plain[size_t(edit::kMatrixByte + 3 * i)] = 0x1f, plain[size_t(edit::kMatrixByte + 3 * i + 1)] = 0, plain[size_t(edit::kMatrixByte + 3 * i + 2)] = 0x3f;
	plain[edit::kMatrixByte] = 13, plain[edit::kMatrixByte + 1] = 63, plain[edit::kMatrixByte + 2] = 9; // ENV 2 > VCA 2
	a.p.loadPatch(plain);
	a.run(0.4);
	for (const auto &[id, v] : std::initializer_list<std::pair<const char *, int>>{{"vco1_saw", 1}, {"vco1_vol", 63}, {"vco2_vol", 0}, {"vcf_freq", 110}, {"vcf_res", 0}, {"vcf_mode", 3}, {"vcf_vca1", 63}, {"vcf_vca2", 0}, {"env2_att", 0}, {"env2_sus", 63}, {"env2_amp", 63}, {"env2_delay", 0}})
		a.set(id, v);
	a.run(1.2, {});
	a.run(0.5, {juce::MidiMessage::noteOn(1, 48, juce::uint8(110))});
	const double open = level(3000), all = level(0);
	a.set("vcf_freq", 45);
	a.run(0.4);
	const double shut = level(3000);
	a.set("vcf_freq", 110);
	a.set("vco1_vol", 0);
	a.run(0.5);
	const double none = level(0);
	a.set("vco1_vol", 63);
	a.set("mod9_src", 14), a.set("mod9_dst", 6), a.set("mod9_amt", -63); // ENV 3 pulls the filter down
	a.set("env3_sus", 63), a.set("env3_amp", 63);
	a.run(1.0);
	const double route = level(3000);
	a.run(0.5, {juce::MidiMessage::noteOff(1, 48), juce::MidiMessage::noteOn(1, 48, juce::uint8(110))});
	const double route2 = level(3000);
	std::printf("     highs %.1f dB; FREQ 45 %.1f; route %.1f, struck again %.1f; all %.1f, VCO 1 VOL 0 %.1f\n", open, shut, route, route2, all, none);
	check(shut < open - 15 && none < all - 20 && route2 < open - 10, "the edits are heard on a held note");
	a.run(0.5, {juce::MidiMessage::noteOff(1, 48)});

	// VOICE PAN, between other edits, and as the unit shows it.
	auto pans = [&] { const auto m = a.p.ram(); return std::vector<int>(m.begin() + fw::kPans, m.begin() + fw::kPans + 6); };
	const auto shownPans = [&] { std::vector<int> s; for (int v = 1; v <= 6; ++v) s.push_back(a.get("pan" + juce::String(v))); return s; };
	check(pans() == std::vector<int>{0, 1, 2, 4, 5, 6} && shownPans() == pans(), "the voices are spread at the start, and the pan knobs show it");
	int bad = 0;
	for (int k = 0; k < 40; ++k) { // to the PAN page and back, each time from another page
		const auto was = a.buffer();
		const auto &q = edit::params()[size_t(r.nextInt(187))];
		const int v = 1 + r.nextInt(6), to = r.nextInt(8), val = q.min + r.nextInt(q.max - q.min + 1);
		auto expect = was;
		expect[size_t(q.byte)] = q.mask != 0 ? uint8_t(val ? was[size_t(q.byte)] | q.mask : was[size_t(q.byte)] & ~q.mask) : uint8_t(val);
		auto want6 = pans();
		want6[size_t(v - 1)] = to;
		a.set("pan" + juce::String(v), to);
		a.set(q.id, val);
		a.run(0.35);
		bad += a.buffer() != expect || pans() != want6 || shownPans() != want6;
	}
	check(bad == 0, "40 pan edits among other edits: each lands, nothing else moves (" + juce::String(bad) + " wrong)");
	for (int v = 1; v <= 6; ++v)
		a.set("pan" + juce::String(v), v % 2 ? 0 : 6);
	a.p.selectUnitPatch(12);
	a.run(0.8);
	check(pans() == std::vector<int>{0, 6, 0, 6, 0, 6}, "alternate, kept through a patch change");

	// Loading from outside: into the edit buffer, the unit's own programs untouched.
	const auto before = a.p.ram();
	auto mine = factory[60];
	presets::setName(mine, "my own 1");
	auto t0 = juce::Time::getMillisecondCounterHiRes();
	a.p.loadPatch(mine);
	const double cpu = juce::Time::getMillisecondCounterHiRes() - t0;
	a.run(0.4);
	check(a.buffer() == mine && a.p.patchName() == "MY OWN 1" && a.wrong() == 0, "a patch loaded from outside (" + juce::String(cpu, 0) + " ms the first time)");
	check(intact(before), "the unit's 100 programs untouched");
	t0 = juce::Time::getMillisecondCounterHiRes();
	a.p.loadPatch(factory[33]);
	std::printf("     the next in %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
	a.run(0.4);
	a.p.storePatch(77, mine);
	a.run(0.5);
	t0 = juce::Time::getMillisecondCounterHiRes();
	while (a.p.readUnitPatches(1000)) {}
	std::printf("     the unit's 100 patches read in %.0f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
	int others = 0;
	for (int i = 0; i < 100; ++i)
		others += i != 77 && a.p.unitPatches()[size_t(i)] != factory[size_t(i)];
	if (others != 0 || a.p.unitPatches()[77] != mine || a.buffer() != mine)
		for (int i = 0; i < 100; ++i)
			for (int k = 0; k < 196; ++k)
				if (const auto &f = i == 77 ? mine : factory[size_t(i)]; a.p.unitPatches()[size_t(i)][size_t(k)] != f[size_t(k)])
					std::printf("     patch %d byte %d: %02x, was %02x\n", i, k, a.p.unitPatches()[size_t(i)][size_t(k)], f[size_t(k)]);
	check(a.p.unitPatches()[77] == mine && others == 0 && a.buffer() == mine, "stored in program 77, and only there");

	// RANDOM: it sounds, it goes back.
	const auto start = a.buffer();
	int silent = 0, loaded = 0;
	for (int i = 0; i < 25; ++i) {
		a.p.randomize(0xff, i % 2 ? 1.0f : 0.5f, true);
		a.run(0.35);
		loaded += a.buffer() != start && a.wrong() == 0;
		const float peak = a.run(0.7, {juce::MidiMessage::noteOn(1, 60, juce::uint8(110))});
		a.run(0.05, {juce::MidiMessage::noteOff(1, 60)});
		if (peak < 0.005f)
			++silent, std::printf("     roll %d peaks at %.1f dBFS\n", i, juce::Decibels::gainToDecibels(peak));
	}
	check(loaded == 25, "25 rolls, each one in the unit and on the knobs");
	check(silent <= 1, "and they sound (" + juce::String(silent) + " silent)");
	const auto last = a.buffer();
	a.p.randomize(0xff, 1.0f, true);
	a.run(0.4);
	a.p.undoRandom();
	a.run(0.4);
	check(a.buffer() == last, "UNDO brings the sound back");

	// The session.
	a.set("vco1_freq", 13);
	a.run(0.4);
	juce::MemoryBlock state;
	a.p.getStateInformation(state);
	const auto was = a.buffer();
	Rig b(512);
	b.p.setStateInformation(state.getData(), int(state.getSize()));
	b.run(0.6);
	check(b.buffer() == was && b.wrong() == 0 && b.get("pan2") == 6 && b.get("pan3") == 0 && b.p.ccOf("vcf_res") == 20, "a session brings back the edited sound, the knobs and the CCs");

	// MULTI: the editor waits, and a preset brings the unit back to SINGLE.
	b.run(0.5, {juce::MidiMessage(std::vector<uint8_t>{0xf0, 0x10, 0x02, 0x0d, 0x02, 0x00, 0xf7}.data(), 7)});
	const bool multi = b.p.multiMode();
	b.p.loadPatch(mine);
	b.run(0.8);
	check(multi && !b.p.multiMode() && b.buffer() == mine, "in MULTI the editor waits; a preset goes back to SINGLE");
	int leaks = 0;
	for (const auto &m : a.out)
		leaks += m.isSysEx();
	check(leaks == 0, "the edits stay off the plugin's MIDI out");

	if (argc > 1) {
		const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]);
		dir.createDirectory();
		a.p.selectUnitPatch(60);
		for (int v = 1; v <= 6; ++v)
			a.set("pan" + juce::String(v), std::array<int, 6>{0, 1, 2, 4, 5, 6}[size_t(v - 1)]);
		a.p.setCc("vcf_res", 71);
		a.run(1.0);
		std::unique_ptr<juce::AudioProcessorEditor> e(a.p.createEditor());
		a.run(0.3);
		save(*e, dir.getChildFile("window.png"), 1.0f);
		e.reset();
		EditorPanel panel(a.p);
		for (int i = 0; i <= 7; ++i) {
			panel.showPageForTests(i);
			a.run(i == 6 ? 3.0 : 0.2);
			save(panel, dir.getChildFile("page" + juce::String(i) + ".png"), 1.3f);
		}
	}
	return fails != 0;
}
