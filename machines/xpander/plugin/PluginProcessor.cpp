#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "xpander/core/warm.h"

#include <chrono>
#include <mutex>

namespace {

constexpr int kRamSize = xpander::MainBoard::kRamSize;

// One warm-up at a time in the process: other instances wait for its result.
std::mutex g_warmMutex;

int midiLength(uint8_t status)
{
	if (status >= 0xf0) {
		switch (status) {
			case 0xf1: case 0xf3: return 2;
			case 0xf2: return 3;
			default: return 1;
		}
	}
	switch (status & 0xf0) {
		case 0xc0: case 0xd0: return 2;
		default: return 3;
	}
}

} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout XpanderProcessor::layout()
{
	juce::AudioProcessorValueTreeState::ParameterLayout l;
	const auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(v, 2); });
	l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("volume", 1), "Volume", juce::NormalisableRange<float>(0.0f, 10.0f),
	                                                  8.0f, attrs));
	using namespace xpander::edit;
	auto choices = [](const char *const *c) {
		juce::StringArray a;
		for (; *c != nullptr; ++c)
			a.add(*c);
		return a;
	};
	for (const auto &p : xpander::edit::params()) {
		const juce::ParameterID id(p.id, 1);
		if (p.choices != nullptr)
			l.add(std::make_unique<juce::AudioParameterChoice>(id, p.name, choices(p.choices), 0));
		else if (p.mask != 0)
			l.add(std::make_unique<juce::AudioParameterBool>(id, p.name, false));
		else
			l.add(std::make_unique<juce::AudioParameterInt>(id, p.name, p.min, p.max, 0));
	}
	for (int i = 1; i <= kRows; ++i) {
		const auto n = juce::String(i);
		l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mod" + n + "_src", 1), "Mod " + n + " Source", choices(kModSource), kNoSource));
		l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID("mod" + n + "_amt", 1), "Mod " + n + " Amount", -63, 63, 0));
		l.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID("mod" + n + "_qnt", 1), "Mod " + n + " Quantize", false));
		l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mod" + n + "_dst", 1), "Mod " + n + " Destination", choices(kDest), 0));
	}
	const int spread[] = {0, 1, 2, 4, 5, 6}; // as a new unit has them
	for (const auto &p : pans())
		l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(p.id, 1), p.name, choices(p.choices), spread[p.byte]));
	return l;
}

// ---- UNIT XP -------------------------------------------------------------------------------------

namespace {

// The controllers a new instance answers to (the General MIDI 2 sound controllers where one fits).
constexpr const char *kDefaultCcs = "74=vcf_freq;71=vcf_res;73=env2_att;75=env2_dec;79=env2_sus;72=env2_rel;76=lfo1_speed;77=lfo1_amp";

} // namespace

void XpanderProcessor::parameterChanged(const juce::String &id, float value)
{
	if (m_syncing && juce::MessageManager::existsAndIsCurrentThread())
		return; // set from the unit's own patch: nothing to send back
	using namespace xpander::edit;
	if (id.startsWith("mod")) {
		const int row = id.substring(3).getIntValue() - 1;
		if (row >= 0 && row < kRows)
			m_pendingRows.fetch_or(1u << row);
	} else if (id.startsWith("pan")) {
		m_pendingEdit[xpander::edit::params().size() + size_t(id.substring(3).getIntValue() - 1)] = juce::roundToInt(value);
	} else {
		const auto &list = xpander::edit::params();
		for (size_t i = 0; i < list.size(); ++i)
			if (id == juce::StringRef(list[i].id.c_str())) {
				m_pendingEdit[i] = juce::jlimit(list[i].min, list[i].max, juce::roundToInt(value));
				break;
			}
	}
	m_edits.fetch_add(1);
	m_lastEditMs = juce::Time::getMillisecondCounter();
}

// The edits go out in a closed loop. An edit acts on whatever page is open, and a page takes the
// firmware 9-20 ms to open, so: the page select, the wait until the RAM shows the page, the edit, the
// wait until the edit buffer shows the value (20 ms on average, more under many notes). What a moving
// knob has already left is skipped.
void XpanderProcessor::service(xpander::Machine &m, int samples)
{
	using namespace xpander;
	auto &ram = m.main().ram();
	m_wait = juce::jmax(0, m_wait - samples);
	m_loadWait = juce::jmax(0, m_loadWait - samples);
	m_confirm = juce::jmax(0, m_confirm - samples);
	m_settle = juce::jmax(0, m_settle - samples);
	m_snapGap = juce::jmax(0, m_snapGap - samples);
	m_multi = ram[fw::kMulti] != 0;
	if (m_multi.load()) // the unit reads another edit buffer
		m_selectSent = false;
	if (!m_selectSent && m_confirm == 0 && serviceLoad(m))
		return;
	if (m_multi.load())
		return;
	// Main software 1.2 also writes a remotely selected page's number to $0042-43, inside the stored
	// patch 00 (on the unit MEMORY PROTECT keeps it out): so protected while an edit is on its way.
	const juce::ScopeGuard protect{[&] { m.main().setMemoryProtect(m_protect.load() || m_selectSent || m_confirm > 0); }};
	ram[fw::kTakesSysex] = 1; // SYSTEMX (MASTER, MIDI, ENABLES), without which the firmware takes no edits
	if (m_confirm > 0) {
		const auto now = fw::editBuffer(ram);
		const int n = int(edit::params().size());
		if (m_confirmParam >= n   ? ram[size_t(fw::kPans + m_confirmParam - n)] == m_confirmValue
		    : m_confirmParam >= 0 ? edit::valueOf(now, edit::params()[size_t(m_confirmParam)]) == m_confirmValue
		                          : m_matrix.agrees(now))
			m_confirm = 0;
		else
			return;
	}
	if (m.main().midiInPending() > 0)
		return; // notes first
	sendEdit(m);
	if (m_selectSent || m_confirm > 0 || m_snapGap > 0 || juce::Time::getMillisecondCounter() - m_lastEditMs.load() < 100)
		return;
	// All sent: a look at the patch, for the knobs, some 20 times a second.
	const juce::SpinLock::ScopedTryLockType l(m_snapLock);
	if (!l.isLocked())
		return;
	m_snapGap = int(m_rate * 0.05);
	const auto now = fw::editBuffer(ram);
	const auto pans = fw::pans(ram);
	if (now == m_snap && pans == m_snapPans)
		return;
	m_snapPans = pans;
	m_snap = now;
	if (!m_matrix.agrees(now)) { // else the editor's rows stay in their places
		m_wantRows = edit::rowsOf(now);
		m_matrix.setUnit(now);
	}
	m_snapRows = m_wantRows;
	m_snapNew = true;
}

void XpanderProcessor::sendEdit(xpander::Machine &m)
{
	using namespace xpander::edit;
	auto &ram = m.main().ram();
	if (m_selectSent) {
		const bool open = xpander::fw::pageOpen(ram, m_out[4], m_out[5]);
		if (!open && m_wait > 0)
			return;
		if (open && m_settle > 0)
			return;
		m_selectSent = false;
		if (open) {
			for (size_t i = 7; i < m_out.size(); ++i)
				m.main().midiIn(m_out[i]);
			m_confirm = int(m_rate * 0.15);
		}
		m_lastEditMs = juce::Time::getMillisecondCounter();
		return;
	}
	const auto &list = xpander::edit::params();
	const int patch = int(list.size()), n = patch + kVoices;
	const int seen = m_edits.load();
	// The matrix takes its turn between the other parameters.
	for (int k = 0; k <= n; ++k) {
		const int i = (m_nextEdit + k) % (n + 1);
		if (i < n) {
			const int v = m_pendingEdit[size_t(i)].exchange(kNoEdit);
			if (v == kNoEdit)
				continue;
			m_out = pageEdit(i < patch ? list[size_t(i)] : pans()[size_t(i - patch)], v);
			m_confirmParam = i;
			m_confirmValue = v;
		} else {
			const uint32_t rows = m_pendingRows.exchange(0);
			for (int r = 0; r < kRows; ++r)
				if ((rows >> r) & 1) {
					const auto &p = m_rowParams[size_t(r)];
					m_wantRows[size_t(r)] = {int(p.source->load()), int(p.amount->load()), int(p.quantize->load()), int(p.dest->load())};
				}
			m_rowsDirty = m_rowsDirty || rows != 0;
			if (!m_rowsDirty)
				continue;
			m_rowsDirty = m_matrix.next(m_wantRows, m_out);
			uint32_t refused = 0;
			for (int r = 0; r < kRows; ++r)
				refused |= uint32_t(m_matrix.refused(m_wantRows, r)) << r;
			m_refused = refused;
			if (!m_rowsDirty)
				continue;
			m_confirmParam = -1;
		}
		m_nextEdit = (i + 1) % (n + 1);
		m_lastEditMs = juce::Time::getMillisecondCounter();
		m_settle = 0;
		if (!xpander::fw::pageOpen(ram, m_out[4], m_out[5])) {
			for (size_t b = 0; b < 7; ++b)
				m.main().midiIn(m_out[b]);
			// To or from PAN the RAM doesn't show when the page is done: its longest, and some.
			if (m_out[4] == kPanPage || ram[xpander::fw::kPage] == kPanPage)
				m_settle = int(m_rate * 0.035);
		}
		m_selectSent = true;
		m_wait = int(m_rate * 0.25);
		return;
	}
	int expected = seen;
	m_edits.compare_exchange_strong(expected, 0);
}

// Loading: the patch in its program's place, the program selected, the place given back.
bool XpanderProcessor::serviceLoad(xpander::Machine &m)
{
	using namespace xpander;
	auto &ram = m.main().ram();
	if (m_loadStep == 0) {
		if (!m_jobWaiting.load())
			return false;
		const juce::SpinLock::ScopedTryLockType l(m_jobLock);
		if (!l.isLocked())
			return true;
		m_load = m_job;
		m_jobWaiting = false;
		// Edits still waiting were for the sound that goes.
		for (size_t i = 0; i < edit::params().size(); ++i)
			m_pendingEdit[i] = kNoEdit;
		m_pendingRows = 0;
		m_rowsDirty = false;
		m_loadStep = 1;
		m_loadWait = 0;
		if (ram[fw::kMulti] != 0) {
			ram[fw::kTakesSysex] = 1;
			for (const uint8_t b : {0xf0, 0x10, 0x02, 0x0d, 0x01, 0x00, 0xf7}) // SINGLE
				m.main().midiIn(b);
			m_loadWait = int(m_rate * 0.3);
		}
	}
	if (m_loadStep == 1) {
		if (ram[fw::kMulti] != 0 && m_loadWait > 0)
			return true;
		m_loadProgram = m_load.program >= 0 ? m_load.program : juce::jlimit(0, fw::kPrograms - 1, int(ram[fw::kProgram]));
		if (m_load.hasImage) {
			if (!m_load.store) {
				m_borrowed = fw::image(ram, m_loadProgram);
				m_borrowedProgram = m_loadProgram;
			}
			fw::setImage(ram, m_loadProgram, m_load.image);
		}
		m_tookPrograms = ram[fw::kTakesPrograms] != 0;
		ram[fw::kTakesPrograms] = 1;
		m.main().midiIn(uint8_t(0xc0 | (ram[fw::kChannel] & 0x0f)));
		m.main().midiIn(uint8_t(m_loadProgram));
		m_loadStep = 2;
		m_loadWait = int(m_rate * 0.5);
		return true;
	}
	if (fw::editBuffer(ram) != m_load.target && m_loadWait > 0)
		return true;
	if (!m_tookPrograms)
		ram[fw::kTakesPrograms] = 0;
	if (m_borrowedProgram.load() >= 0) {
		fw::setImage(ram, m_borrowedProgram.load(), m_borrowed);
		m_borrowedProgram = -1;
	}
	m_loadStep = 0;
	m_snapGap = 0;
	m_lastEditMs = 0;
	return false;
}

// The unit's own software packs a patch into its memory's form, on a second unit that isn't heard.
xpander::Machine &XpanderProcessor::packer()
{
	if (m_packer == nullptr) {
		m_packer = std::make_unique<xpander::Machine>(m_mainRom.data(), m_voiceRom.data());
		m_packer->prepare(48000);
		const auto r = ram();
		std::copy(r.begin(), r.end(), m_packer->main().ram().begin());
		auto &p = m_packer->main().ram();
		p[xpander::fw::kTakesSysex] = p[xpander::fw::kTakesPrograms] = 1;
		p[xpander::fw::kChannel] = 0;
		xpander::boot(*m_packer);
		if (p[xpander::fw::kMulti] != 0) {
			for (const uint8_t b : {0xf0, 0x10, 0x02, 0x0d, 0x01, 0x00, 0xf7})
				m_packer->main().midiIn(b);
			m_packer->idle(14400);
		}
	}
	return *m_packer;
}

xpander::fw::Image XpanderProcessor::packed(const xpander::edit::Patch &patch)
{
	auto &m = packer();
	m.main().midiOut().clear();
	for (const auto b : xpander::presets::sysex(patch, 0))
		m.main().midiIn(b);
	m.idle(9600); // 128 ms on the wire, and the packing
	return xpander::fw::image(m.main().ram(), 0);
}

// One of the unit's patches, if it changed since: unpacked by the second unit.
bool XpanderProcessor::readUnitPatch(const xpander::fw::Ram &from, int program)
{
	using namespace xpander;
	const auto n = size_t(program);
	const auto image = fw::image(from, program);
	if (m_unitRead[n] && m_unitImages[n] == image)
		return false;
	auto &m = packer();
	fw::setImage(m.main().ram(), program, image);
	// Its dump, as another Xpander would ask for it: 399 bytes, 128 ms of the unit's time.
	auto &out = m.main().midiOut();
	out.clear();
	for (const uint8_t b : std::array<uint8_t, 7>{0xf0, 0x10, 0x02, 0x00, 0x00, uint8_t(program), 0xf7})
		m.main().midiIn(b);
	for (int k = 0; k < 40 && (out.empty() || out.back() != 0xf7); ++k)
		m.idle(960);
	const auto got = xpander::presets::parseFile({out.data(), out.size()});
	out.clear();
	if (got.empty())
		return true; // asked again next time
	m_unitPatches[n] = got.front();
	m_unitImages[n] = image;
	m_unitRead[n] = true;
	return true;
}

bool XpanderProcessor::readUnitPatches(int ms)
{
	if (!m_romOk || m_warming.load())
		return false;
	const auto now = ram();
	xpander::fw::Ram r;
	if (now.size() != r.size())
		return false;
	std::copy(now.begin(), now.end(), r.begin());
	const auto start = juce::Time::getMillisecondCounter();
	for (int n = 0; n < xpander::fw::kPrograms; ++n) {
		readUnitPatch(r, n);
		if (juce::Time::getMillisecondCounter() - start >= juce::uint32(ms))
			return true;
	}
	return false;
}

void XpanderProcessor::loadPatch(const xpander::edit::Patch &p)
{
	if (!m_romOk || m_warming.load())
		return;
	Job j;
	j.hasImage = true;
	j.image = packed(p);
	j.target = p;
	const juce::SpinLock::ScopedLockType l(m_jobLock);
	m_job = j;
	m_jobWaiting = true;
}

void XpanderProcessor::selectUnitPatch(int program)
{
	const auto now = ram();
	xpander::fw::Ram r;
	if (!m_romOk || m_warming.load() || now.size() != r.size())
		return;
	std::copy(now.begin(), now.end(), r.begin());
	readUnitPatch(r, program);
	Job j;
	j.program = program;
	j.target = m_unitPatches[size_t(program)];
	const juce::SpinLock::ScopedLockType l(m_jobLock);
	m_job = j;
	m_jobWaiting = true;
}

void XpanderProcessor::storePatch(int program, const xpander::edit::Patch &p)
{
	if (!m_romOk || m_protect.load())
		return;
	Job j;
	j.program = program;
	j.hasImage = j.store = true;
	j.image = packed(p);
	j.target = p;
	const juce::SpinLock::ScopedLockType l(m_jobLock);
	m_job = j;
	m_jobWaiting = true;
}

// ---- RANDOM ----------------------------------------------------------------------------------------

void XpanderProcessor::randomize(int sections, float amount, bool playable)
{
	using namespace xpander::edit;
	if (!patchKnown())
		return;
	amount = juce::jlimit(0.0f, 1.0f, amount);
	Patch p = m_shown;
	auto put = [&p](const Param &q, int v) {
		auto &b = p[size_t(q.byte)];
		b = q.mask != 0 ? uint8_t(v != 0 ? b | q.mask : b & ~q.mask) : uint8_t(v);
	};
	auto find = [](const char *id) -> const Param & {
		for (const auto &q : xpander::edit::params())
			if (q.id == id)
				return q;
		jassertfalse;
		return xpander::edit::params().front();
	};
	auto section = [](const Param &q) {
		const auto s = q.id.substr(0, 3);
		return s == "vco" ? (q.id[3] == '1' ? RVco1 : RVco2) : s == "vcf" ? RVcf : s == "env" ? REnv : s == "lfo" ? RLfo : s == "rmp" || s == "trk" ? RRamp : RFmLag;
	};
	auto roll = [&](int old, int min, int max, bool choice) {
		const int to = min + m_random.nextInt(max - min + 1);
		return choice ? (m_random.nextFloat() < amount ? to : old) : juce::jlimit(min, max, juce::roundToInt(float(old) + float(to - old) * amount));
	};
	for (const auto &q : xpander::edit::params())
		if ((section(q) & sections) != 0) {
			// Not rolled: outside triggers, which nothing here plays.
			if (q.id.size() > 5 && q.id.substr(4) == "_ext")
				continue;
			put(q, roll(valueOf(p, q), q.min, q.max, q.choices != nullptr || q.mask != 0));
		}
	if ((sections & RMatrix) != 0) {
		std::array<int, kDests> used{};
		int at = 0;
		const auto rows = rowsOf(p);
		const int rolled = juce::roundToInt(4.0f + 8.0f * amount); // rows beyond those stay free, if they are
		for (int i = 0; i < kRows; ++i) {
			auto w = rows[size_t(i)];
			if (w.source != kNoSource || i < rolled) {
				w.source = roll(w.source, 0, kNoSource - 1, true);
				w.dest = roll(w.dest, 0, kDests - 1, true);
				w.amount = roll(w.amount, -63, 63, false);
			}
			// The amplifiers are the envelopes': the roll leaves them alone when it has to stay playable.
			if (playable && (w.dest == 8 || w.dest == 9) && !(w == rows[size_t(i)]))
				w = rows[size_t(i)];
			if (w.source == kNoSource || used[size_t(w.dest)] >= kPerDest)
				continue;
			++used[size_t(w.dest)];
			auto *e = &p[size_t(kMatrixByte + 3 * at++)];
			e[0] = uint8_t(w.source);
			e[1] = uint8_t(std::abs(w.amount) | (w.amount < 0 ? 0x40 : 0) | (w.quantize != 0 ? 0x80 : 0));
			e[2] = uint8_t(w.dest);
		}
		for (; at < kRows; ++at) {
			p[size_t(kMatrixByte + 3 * at)] = 0x1f;
			p[size_t(kMatrixByte + 3 * at + 1)] = 0;
			p[size_t(kMatrixByte + 3 * at + 2)] = 0x3f;
		}
	}
	if (playable) {
		auto clamp = [&](const char *id, int lo, int hi) {
			const auto &q = find(id);
			put(q, juce::jlimit(lo, hi, valueOf(p, q)));
		};
		if ((sections & RVcf) != 0) {
			clamp("vcf_freq", 30, 127), clamp("vcf_res", 0, 50);
			clamp("vcf_keyb", 1, 1);
		}
		if ((sections & (RVco1 | RVco2)) != 0) {
			auto sounds = [&](const char *o) {
				const juce::String s(o);
				return valueOf(p, find((s + "_vol").toRawUTF8())) > 20 &&
				       valueOf(p, find((s + "_tri").toRawUTF8())) + valueOf(p, find((s + "_saw").toRawUTF8())) + valueOf(p, find((s + "_pulse").toRawUTF8())) > 0;
			};
			if (!sounds("vco1") && !sounds("vco2")) {
				const juce::String o((sections & RVco1) != 0 ? "vco1" : "vco2");
				put(find((o + "_saw").toRawUTF8()), 1);
				put(find((o + "_vol").toRawUTF8()), 63);
			}
			for (const char *id : {"vco1_keyb", "vco2_keyb"})
				clamp(id, 1, 1);
			clamp("vco1_pw", 6, 57), clamp("vco2_pw", 6, 57);
		}
		if ((sections & RFmLag) != 0)
			clamp("lag_rate", 0, 25);
		// The envelopes that open the VCAs speak and end. With none, VCA 2 gets envelope 2.
		bool opens1 = valueOf(p, find("vcf_vca1")) > 20, opens2 = valueOf(p, find("vcf_vca2")) > 20;
		for (const auto &w : rowsOf(p))
			if ((w.dest == 8 || w.dest == 9) && w.source >= 12 && w.source <= 16 && w.amount > 20) {
				(w.dest == 8 ? opens1 : opens2) = true;
				if ((sections & REnv) != 0) {
					const auto e = "env" + juce::String(w.source - 11) + "_";
					const std::pair<const char *, std::pair<int, int>> keep[] = {{"amp", {45, 63}}, {"delay", {0, 6}}, {"att", {0, 38}},
					                                                             {"dec", {12, 63}}, {"sus", {25, 63}}, {"rel", {0, 42}},
					                                                             {"free", {0, 0}}, {"dadr", {0, 0}}, {"lfo", {0, 0}}, {"gated", {0, 0}}};
					for (const auto &[id, range] : keep)
						clamp((e + id).toRawUTF8(), range.first, range.second);
				}
			}
		if (!opens1)
			clamp("vcf_vca1", 45, 63);
		if (!opens2)
			clamp("vcf_vca2", 45, 63);
	}
	m_beforeRandom = m_shown;
	m_canUndo = true;
	loadPatch(p);
}

void XpanderProcessor::undoRandom()
{
	if (!m_canUndo)
		return;
	m_canUndo = false;
	loadPatch(m_beforeRandom);
}

void XpanderProcessor::timerCallback()
{
	using namespace xpander::edit;
	const int learned = m_learned.exchange(-1);
	if (learned >= 0 && m_learnId.isNotEmpty()) {
		setCc(m_learnId, learned);
		m_learnId.clear();
	}
	for (size_t cc = 0; cc < 128; ++cc) {
		const int v = m_ccValue[cc].exchange(-1);
		if (v < 0)
			continue;
		if (auto *p = m_params.getParameter(m_ccId[cc]))
			p->setValueNotifyingHost(float(v) / 127.0f);
	}
	Patch now;
	Rows rows;
	Pans pan;
	{
		const juce::SpinLock::ScopedTryLockType l(m_snapLock);
		if (!l.isLocked() || !m_snapNew || juce::Time::getMillisecondCounter() - m_lastEditMs.load() < 60)
			return; // a knob is moving: the next look
		m_snapNew = false;
		now = m_snap;
		rows = m_snapRows;
		pan = m_snapPans;
	}
	const juce::ScopedValueSetter<bool> syncing(m_syncing, true);
	auto set = [this](const juce::String &id, int v) {
		auto *p = m_params.getParameter(id);
		const float to = p->convertTo0to1(float(v));
		if (std::abs(p->getValue() - to) > 1e-5f)
			p->setValueNotifyingHost(to);
	};
	const auto &list = xpander::edit::params();
	for (size_t i = 0; i < list.size(); ++i)
		if (m_pendingEdit[i].load() == kNoEdit)
			set(list[i].id, valueOf(now, list[i]));
	for (const auto &p : pans())
		if (m_pendingEdit[list.size() + size_t(p.byte)].load() == kNoEdit)
			set(p.id, pan[size_t(p.byte)] & 7);
	for (int r = 0; r < kRows; ++r) {
		if ((m_pendingRows.load() >> r) & 1)
			continue;
		const auto n = "mod" + juce::String(r + 1);
		set(n + "_src", rows[size_t(r)].source);
		set(n + "_amt", rows[size_t(r)].amount);
		set(n + "_qnt", rows[size_t(r)].quantize);
		set(n + "_dst", rows[size_t(r)].dest);
	}
	m_shown = now;
	m_patchName = xpander::presets::nameOf(now);
	if (m_patchName.isEmpty())
		m_patchName = "(no name)";
}

bool XpanderProcessor::takeController(const juce::MidiMessage &msg)
{
	if (!msg.isController() || msg.getControllerNumber() >= 120)
		return false;
	const auto cc = size_t(msg.getControllerNumber());
	if (m_learning.exchange(false)) {
		m_learned = int(cc);
		return true;
	}
	if (!m_ccMapped[cc].load())
		return false;
	m_ccValue[cc] = msg.getControllerValue();
	return true;
}

int XpanderProcessor::ccOf(const juce::String &id) const
{
	for (int cc = 0; cc < 128; ++cc)
		if (m_ccId[size_t(cc)] == id)
			return cc;
	return -1;
}

void XpanderProcessor::setCc(const juce::String &id, int cc)
{
	for (size_t i = 0; i < 128; ++i)
		if (m_ccId[i] == id || int(i) == cc) {
			m_ccMapped[i] = false;
			m_ccId[i].clear();
		}
	if (cc >= 0 && cc < 120 && m_params.getParameter(id) != nullptr) {
		m_ccId[size_t(cc)] = id;
		m_ccMapped[size_t(cc)] = true;
	}
}

juce::String XpanderProcessor::saveCcMap() const
{
	juce::StringArray a;
	for (size_t i = 0; i < 128; ++i)
		if (m_ccId[i].isNotEmpty())
			a.add(juce::String(int(i)) + "=" + m_ccId[i]);
	return a.joinIntoString(";");
}

void XpanderProcessor::loadCcMap(const juce::String &text)
{
	for (size_t i = 0; i < 128; ++i) {
		m_ccMapped[i] = false;
		m_ccId[i].clear();
	}
	for (const auto &e : juce::StringArray::fromTokens(text, ";", ""))
		setCc(e.fromFirstOccurrenceOf("=", false, false), e.getIntValue());
}

XpanderProcessor::XpanderProcessor(const std::vector<const juce::MemoryBlock *> &main,
                                   const std::vector<const juce::MemoryBlock *> &voice, lemus::Artwork artwork,
                                   const juce::MemoryBlock *patches)
	: AudioProcessor([] {
		  auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
		  for (const char *n : {"VOICE 1", "VOICE 2", "VOICE 3", "VOICE 4", "VOICE 5", "VOICE 6"})
			  b = b.withOutput(n, juce::AudioChannelSet::mono(), false);
		  return b;
	  }()),
	  m_params(*this, nullptr, "XPANDER", layout()), m_artwork(std::move(artwork)), m_pendingEdit(xpander::edit::params().size() + xpander::edit::kVoices)
{
	for (auto &e : m_pendingEdit)
		e = kNoEdit;
	for (auto &v : m_ccValue)
		v = -1;
	for (const auto &p : xpander::edit::params())
		m_params.addParameterListener(p.id, this);
	for (const auto &p : xpander::edit::pans())
		m_params.addParameterListener(p.id, this);
	for (int i = 0; i < xpander::edit::kRows; ++i) {
		const auto n = "mod" + juce::String(i + 1);
		for (const char *k : {"_src", "_amt", "_qnt", "_dst"})
			m_params.addParameterListener(n + k, this);
		m_rowParams[size_t(i)] = {m_params.getRawParameterValue(n + "_src"), m_params.getRawParameterValue(n + "_amt"),
		                          m_params.getRawParameterValue(n + "_qnt"), m_params.getRawParameterValue(n + "_dst")};
	}
	loadCcMap(kDefaultCcs);
	startTimerHz(60);
	m_volume = m_params.getRawParameterValue("volume");
	m_queue.reserve(256);
	m_midiOutBytes.reserve(256);
	m_romOk = main.size() == 4 && voice.size() == 2;
	for (const auto *b : main)
		m_romOk = m_romOk && b != nullptr && b->getSize() == 8192;
	for (const auto *b : voice)
		m_romOk = m_romOk && b != nullptr && b->getSize() == 8192;
	if (!m_romOk)
		return;
	for (const auto *b : main)
		m_mainRom.insert(m_mainRom.end(), static_cast<const uint8_t *>(b->getData()), static_cast<const uint8_t *>(b->getData()) + 8192);
	for (const auto *b : voice)
		m_voiceRom.insert(m_voiceRom.end(), static_cast<const uint8_t *>(b->getData()), static_cast<const uint8_t *>(b->getData()) + 8192);
	if (patches != nullptr)
		m_patches.assign(static_cast<const uint8_t *>(patches->getData()), static_cast<const uint8_t *>(patches->getData()) + patches->getSize());

	juce::MemoryBlock cached;
	if (warmCacheFile().loadFileAsData(cached) && cached.getSize() == size_t(kRamSize)) {
		const auto *p = static_cast<const uint8_t *>(cached.getData());
		const std::vector<uint8_t> ram(p, p + kRamSize);
		m_machine = newMachine(&ram);
	} else {
		m_machine = newMachine(nullptr);
		startWarmUp();
	}
}

XpanderProcessor::~XpanderProcessor()
{
	stopTimer();
	m_cancelWarm = true;
	if (m_warmThread.joinable())
		m_warmThread.join();
}

juce::File XpanderProcessor::warmCacheFile() const
{
	return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
	    .getChildFile("Application Support")
#endif
	    .getChildFile("Lemus")
	    .getChildFile("xpander")
	    .getChildFile(m_patches.empty() ? xpander::kFactoryFile : xpander::kFactoryPatchesFile);
}

std::unique_ptr<xpander::Machine> XpanderProcessor::newMachine(const std::vector<uint8_t> *ram, bool live) const
{
	auto m = std::make_unique<xpander::Machine>(m_mainRom.data(), m_voiceRom.data());
	m->prepare(m_rate);
	if (ram != nullptr && ram->size() == size_t(kRamSize))
		std::copy(ram->begin(), ram->end(), m->main().ram().begin());
	m->main().setMemoryProtect(m_protect.load());
	if (live)
		m->powerOn();
	else
		xpander::boot(*m);
	return m;
}

void XpanderProcessor::startWarmUp()
{
	m_warming = true;
	m_warmThread = std::thread([this] {
		std::unique_lock<std::mutex> lock(g_warmMutex, std::defer_lock);
		while (!lock.try_lock()) {
			if (m_cancelWarm)
				return;
			std::this_thread::sleep_for(std::chrono::milliseconds(200));
		}
		std::vector<uint8_t> ram;
		juce::MemoryBlock cached;
		if (warmCacheFile().loadFileAsData(cached) && cached.getSize() == size_t(kRamSize)) {
			// Another instance did it while this one waited.
			const auto *p = static_cast<const uint8_t *>(cached.getData());
			ram.assign(p, p + kRamSize);
		} else {
			xpander::Machine m(m_mainRom.data(), m_voiceRom.data());
			m.prepare(48000);
			const auto result = xpander::warmUp(m, m_mainRom.data(), [this] { return m_cancelWarm.load(); }, m_patches);
			if (m_cancelWarm)
				return;
			ram.assign(m.main().ram().begin(), m.main().ram().end());
			if (result.ok) {
				auto f = warmCacheFile();
				f.getParentDirectory().createDirectory();
				f.replaceWithData(ram.data(), ram.size());
			}
		}
		auto next = newMachine(&ram);
		{
			const juce::SpinLock::ScopedLockType l(m_swapLock);
			m_pending = std::move(next);
		}
		m_warming = false;
	});
}

void XpanderProcessor::waitForWarmUp()
{
	if (m_warmThread.joinable())
		m_warmThread.join();
}

bool XpanderProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
	const auto out = layouts.getMainOutputChannelSet();
	if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
		return false;
	for (int b = 1; b < layouts.outputBuses.size(); ++b) {
		const auto &set = layouts.outputBuses.getReference(b);
		if (!set.isDisabled() && set != juce::AudioChannelSet::mono())
			return false;
	}
	return layouts.inputBuses.isEmpty();
}

void XpanderProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
	m_rate = sampleRate;
	m_scratch.assign(size_t(std::max(samplesPerBlock, 1)) * 8, 0.0f);
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	if (m_machine)
		m_machine->prepare(sampleRate);
	setLatencySamples(m_machine ? juce::roundToInt(m_machine->latencySamples()) : 0);
}

void XpanderProcessor::setSwitch(int column, int row, bool down)
{
	const juce::SpinLock::ScopedLockType l(m_queueLock);
	m_queue.push_back({PanelEvent::Switch, column, row, down});
}

void XpanderProcessor::turnEncoder(int encoder, int steps)
{
	const juce::SpinLock::ScopedLockType l(m_queueLock);
	m_queue.push_back({PanelEvent::Encoder, encoder, steps, false});
}

void XpanderProcessor::setMemoryProtect(bool on) { m_protect = on; }

void XpanderProcessor::setPowered(bool on)
{
	if (on == m_powered.load())
		return;
	if (on && m_romOk) {
		// The firmware starts again from the battery RAM (built here, swapped in by the audio thread),
		// live, as on the unit: the audio thread runs its start in real time, the displays blank and
		// the output silent for about 1.9 s, then the patch page. Panel input queued while the unit was
		// off is dropped, as a unit that is off takes none; keys still held are down from the reset,
		// for the firmware's power-up combinations (CLEAR: the software reset).
		{
			const juce::SpinLock::ScopedLockType l(m_queueLock);
			auto held = m_held;
			for (const auto &e : m_queue)
				if (e.kind == PanelEvent::Switch) {
					auto &c = held[size_t(e.a & 7)];
					c = uint8_t(e.down ? (c | 1 << e.b) : (c & ~(1 << e.b)));
				}
			m_queue.clear();
			for (int c = 0; c < 8; ++c)
				for (int row = 0; row < 8; ++row)
					if ((held[size_t(c)] >> row) & 1)
						m_queue.push_back({PanelEvent::Switch, c, row, true});
		}
		const auto r = ram();
		auto next = newMachine(&r, true);
		const juce::SpinLock::ScopedLockType l(m_swapLock);
		m_pending = std::move(next);
	}
	m_powered = on;
}

void XpanderProcessor::feedMidi(xpander::Machine &m, const juce::MidiMessage &msg)
{
	// System exclusive not Oberheim's (nor a universal identity request) stays out of the firmware:
	// Logic and GarageBand send an instrument a master fine tuning and a MIDI tuning dump (about 420
	// bytes) at each Play, and at MIDI's 0.32 ms a byte through the UART it held the first notes back
	// about 130 ms (RULES.md; tests/plugin.cpp). The firmware ignores them.
	if (msg.isSysEx()) {
		const auto *s = msg.getSysExData();
		const int n = msg.getSysExDataSize();
		const bool identity = n == 4 && s[0] == 0x7e && s[2] == 0x06 && s[3] == 0x01;
		if (!identity && (n < 1 || s[0] != 0x10))
			return;
	}
	const auto *d = msg.getRawData();
	for (int i = 0; i < msg.getRawDataSize(); ++i)
		m.main().midiIn(d[i]);
}

void XpanderProcessor::collectMidiOut(xpander::Machine &m, juce::MidiBuffer &out, int sample)
{
	auto &bytes = m.main().midiOut();
	for (const auto b : bytes) {
		if (b >= 0xf8) {
			out.addEvent(&b, 1, sample); // real-time bytes stand alone
			continue;
		}
		if (b >= 0x80 && !(m_midiOutBytes.size() > 0 && m_midiOutBytes[0] == 0xf0 && b == 0xf7))
			m_midiOutBytes.clear();
		m_midiOutBytes.push_back(b);
		const uint8_t status = m_midiOutBytes[0];
		if (status < 0x80) {
			m_midiOutBytes.clear(); // data with no status: dropped
			continue;
		}
		if (status == 0xf0) {
			if (b == 0xf7) {
				// With SYSTEMX on the unit reports every page and edit (0A, 0B, 0E, 0F): kept in, so a
				// host that routes MIDI back can't loop them. Dumps go out.
				const uint8_t op = m_midiOutBytes.size() > 3 ? m_midiOutBytes[3] : 0;
				if (op < 0x0a || op > 0x0f || m_midiOutBytes[1] != 0x10)
					out.addEvent(m_midiOutBytes.data(), int(m_midiOutBytes.size()), sample);
				m_midiOutBytes.clear();
			}
			continue;
		}
		if (int(m_midiOutBytes.size()) == midiLength(status)) {
			out.addEvent(m_midiOutBytes.data(), int(m_midiOutBytes.size()), sample);
			m_midiOutBytes.resize(1); // running status
			if (status >= 0xf0)
				m_midiOutBytes.clear();
		}
	}
	bytes.clear();
}

void XpanderProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
	juce::ScopedNoDenormals noDenormals;
	const int n = buffer.getNumSamples();
	{
		const juce::SpinLock::ScopedTryLockType l(m_swapLock);
		if (l.isLocked() && m_pending) {
			m_machine = std::move(m_pending);
			m_selectSent = m_rowsDirty = false;
			m_confirm = m_loadStep = 0;
			m_borrowedProgram = -1;
			m_snapNew = false;
			m_snap = {};
			m_machine->prepare(m_rate);
		}
	}
	if (!m_romOk || !m_machine || !m_powered.load()) {
		buffer.clear();
		midi.clear();
		if (!m_powered.load()) {
			const juce::SpinLock::ScopedTryLockType l(m_displayLock);
			if (l.isLocked()) {
				m_display.vfd = {};
				m_display.led1 = m_display.led2 = 0xff;
			}
		}
		return;
	}
	auto &m = *m_machine;
	m.setVolume(double(m_volume->load()) / 10.0);
	m.main().setMemoryProtect(m_protect.load() || m_selectSent || m_confirm > 0);
	{
		const juce::SpinLock::ScopedLockType l(m_queueLock);
		for (const auto &e : m_queue) {
			if (e.kind == PanelEvent::Switch) {
				m.main().setSwitch(e.a, e.b, e.down);
				auto &c = m_held[size_t(e.a & 7)];
				c = uint8_t(e.down ? (c | 1 << e.b) : (c & ~(1 << e.b)));
			} else
				m.main().turnEncoder(e.a, e.b);
		}
		m_queue.clear();
	}

	auto mainBus = getBusBuffer(buffer, false, 0);
	float *left = mainBus.getWritePointer(0);
	float *right = mainBus.getNumChannels() > 1 ? mainBus.getWritePointer(1) : nullptr;
	if (m_scratch.size() < size_t(n) * 8)
		m_scratch.assign(size_t(n) * 8, 0.0f);
	float *scratchR = m_scratch.data();
	std::array<float *, xpander::Machine::kVoices> voices{};
	bool anyVoice = false;
	for (int v = 0; v < xpander::Machine::kVoices; ++v) {
		if (v + 1 < getBusCount(false)) {
			auto b = getBusBuffer(buffer, false, v + 1);
			if (b.getNumChannels() > 0) {
				voices[size_t(v)] = b.getWritePointer(0);
				anyVoice = true;
			}
		}
		if (voices[size_t(v)] == nullptr)
			voices[size_t(v)] = m_scratch.data() + size_t(n) * size_t(2 + v);
	}

	juce::MidiBuffer out;
	int pos = 0;
	auto chunk = [&](int to) {
		float *r = right != nullptr ? right + pos : scratchR + pos;
		std::array<float *, xpander::Machine::kVoices> vo{};
		for (int v = 0; v < xpander::Machine::kVoices; ++v)
			vo[size_t(v)] = voices[size_t(v)] + pos;
		m.process(left + pos, r, to - pos, anyVoice ? vo.data() : nullptr);
		pos = to;
	};
	auto run = [&](int to) {
		// In steps, so that an edit or a load doesn't wait for whole blocks.
		while (to > pos) {
			const int step = juce::jmin(to - pos, busy() ? 64 : 1024);
			chunk(pos + step);
			service(m, step);
		}
	};
	for (const auto meta : midi) {
		run(juce::jlimit(0, n, meta.samplePosition));
		if (!takeController(meta.getMessage()))
			feedMidi(m, meta.getMessage());
	}
	run(n);
	m_asleep.store(m.asleep(), std::memory_order_relaxed);
	collectMidiOut(m, out, juce::jmax(0, n - 1));
	midi.swapWith(out);
	if (right == nullptr)
		for (int i = 0; i < n; ++i)
			left[i] = 0.5f * (left[i] + scratchR[i]);
	// the level standard, on what was written: the mix and the voices' own outputs
	const float gain = outputGain();
	juce::FloatVectorOperations::multiply(left, gain, n);
	if (right != nullptr)
		juce::FloatVectorOperations::multiply(right, gain, n);
	if (anyVoice)
		for (float *v : voices)
			juce::FloatVectorOperations::multiply(v, gain, n);

	const juce::SpinLock::ScopedTryLockType l(m_displayLock);
	if (l.isLocked()) {
		m_display.vfd = m.main().display();
		m_display.led1 = m.main().led1();
		m_display.led2 = m.main().led2();
		m_display.switches = m_held;
		m_solvers = m.solverStats();
	}
}

xpander::Solvers XpanderProcessor::solverStats() const
{
	const juce::SpinLock::ScopedLockType l(m_displayLock);
	return m_solvers;
}

XpanderProcessor::Display XpanderProcessor::display() const
{
	const juce::SpinLock::ScopedLockType l(m_displayLock);
	return m_display;
}

std::string XpanderProcessor::displayText(int d) const
{
	if (!m_romOk)
		return {};
	return xpander::displayText(m_mainRom.data(), display().vfd, d);
}

juce::String XpanderProcessor::status() const
{
	if (!m_romOk)
		return "ROMs missing";
	if (m_warming)
		return "TUNING: first start, the unit resets its memory and tunes itself";
	return {};
}

std::vector<uint8_t> XpanderProcessor::ram() const
{
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	if (m_pending)
		return {m_pending->main().ram().begin(), m_pending->main().ram().end()};
	if (!m_machine)
		return {};
	std::vector<uint8_t> r(m_machine->main().ram().begin(), m_machine->main().ram().end());
	if (const int n = m_borrowedProgram.load(); n >= 0) {
		// a place is borrowed (loadPatch): its own patch goes out
		std::copy_n(m_borrowed.begin(), xpander::fw::kStored, r.begin() + n * xpander::fw::kStored);
		std::copy_n(m_borrowed.begin() + xpander::fw::kStored, xpander::fw::kStoredName, r.begin() + xpander::fw::kNames + n * xpander::fw::kStoredName);
	}
	return r;
}

void XpanderProcessor::setRam(const std::vector<uint8_t> &ram)
{
	if (!m_romOk)
		return;
	m_cancelWarm = true;
	if (m_warmThread.joinable())
		m_warmThread.join();
	m_warming = false;
	auto next = newMachine(&ram);
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	m_pending = std::move(next);
}

void XpanderProcessor::getStateInformation(juce::MemoryBlock &destData)
{
	auto state = m_params.copyState();
	state.setProperty("model", modelVersion(), nullptr);
	state.setProperty("protect", m_protect.load(), nullptr);
	state.setProperty("ccs", saveCcMap(), nullptr);
	state.setProperty("power", m_powered.load(), nullptr);
	const auto r = ram();
	if (!r.empty())
		state.setProperty("ram", juce::MemoryBlock(r.data(), r.size()).toBase64Encoding(), nullptr);
	if (auto xml = state.createXml())
		copyXmlToBinary(*xml, destData);
}

void XpanderProcessor::setStateInformation(const void *data, int sizeInBytes)
{
	auto xml = getXmlFromBinary(data, sizeInBytes);
	if (xml == nullptr || !xml->hasTagName(m_params.state.getType()))
		return;
	auto state = juce::ValueTree::fromXml(*xml);
	m_modelVersion = juce::jlimit(1, kModelVersion, int(state.getProperty("model", 1)));
	m_protect = bool(state.getProperty("protect", false));
	m_powered = bool(state.getProperty("power", true));
	loadCcMap(state.getProperty("ccs", kDefaultCcs).toString());
	juce::MemoryBlock block;
	std::vector<uint8_t> r;
	if (block.fromBase64Encoding(state.getProperty("ram").toString()) && block.getSize() == size_t(kRamSize)) {
		const auto *p = static_cast<const uint8_t *>(block.getData());
		r.assign(p, p + kRamSize);
	}
	state.removeProperty("model", nullptr);
	state.removeProperty("protect", nullptr);
	state.removeProperty("ccs", nullptr);
	state.removeProperty("power", nullptr);
	state.removeProperty("ram", nullptr);
	m_params.replaceState(state);
	// The session's sound is in its battery RAM: the knobs that just moved are not edits.
	for (auto &e : m_pendingEdit)
		e = kNoEdit;
	m_pendingRows = 0;
	if (!r.empty())
		setRam(r);
}

juce::AudioProcessorEditor *XpanderProcessor::createEditor() { return new XpanderEditor(*this); }
