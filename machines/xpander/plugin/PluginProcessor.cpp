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
	return l;
}

// ---- UNIT XP -------------------------------------------------------------------------------------

namespace {

// Where the single patch's edit buffer sits in the battery RAM (main software 1.2), or -1 while it
// isn't measured: the knobs then edit the unit but don't follow it.
constexpr int kEditBuffer = -1;

// The controllers a new instance answers to (the General MIDI 2 sound controllers where one fits).
constexpr const char *kDefaultCcs = "74=vcf_freq;71=vcf_res;73=env2_att;75=env2_dec;79=env2_sus;72=env2_rel;76=lfo1_speed;77=lfo1_amp";

// SYSTEMX on (MASTER, MIDI, ENABLES), without which the firmware takes no edits; a unit starts with
// it off. The soft key only toggles, so it is pressed only when the display doesn't underline it.
void enableSysex(xpander::Machine &m, const uint8_t *rom)
{
	auto tap = [&](int col, int row) {
		m.main().setSwitch(col, row, true);
		m.idle(2400);
		m.main().setSwitch(col, row, false);
		m.idle(2400);
	};
	tap(1, 7);
	tap(3, 1);
	tap(3, 2);
	m.idle(4800);
	for (int d = 0; d < 3; ++d) {
		const auto at = xpander::displayText(rom, m.main().display(), d).find("SYSTEMX");
		if (at != std::string::npos && (m.main().display()[size_t(d)][at] & 1) == 0)
			tap(3, 0);
	}
	tap(3, 6); // the VCO 1 page, where a unit starts
}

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
	} else {
		const auto &list = xpander::edit::params();
		for (size_t i = 0; i < list.size(); ++i)
			if (id == juce::StringRef(list[i].id.c_str())) {
				m_pendingEdit[i] = juce::jlimit(list[i].min, list[i].max, juce::roundToInt(value));
				break;
			}
	}
	m_lastEditMs = juce::Time::getMillisecondCounter();
}

// One waiting edit into MIDI IN, when the line is idle and the firmware has had a moment with the last
// one. The values a moving knob has already left are skipped.
void XpanderProcessor::sendEdit(xpander::Machine &m, int samples)
{
	using namespace xpander::edit;
	m_editGap = juce::jmax(0, m_editGap - samples);
	if (m_editGap > 0 || m.main().midiInPending() > 0)
		return;
	Message out;
	auto send = [&] {
		for (const auto b : out)
			m.main().midiIn(b);
		m_editGap = int(m_rate * 0.010); // the 19 bytes take 6 ms; 4 ms to act on them
	};
	const auto &list = xpander::edit::params();
	const int n = int(list.size());
	// The matrix takes its turn between the other parameters.
	for (int k = 0; k <= n; ++k) {
		const int i = (m_nextEdit + k) % (n + 1);
		if (i < n) {
			const int v = m_pendingEdit[size_t(i)].exchange(kNoEdit);
			if (v == kNoEdit)
				continue;
			out = pageEdit(list[size_t(i)], v);
		} else {
			const uint32_t rows = m_pendingRows.exchange(0);
			for (int r = 0; r < kRows; ++r)
				if ((rows >> r) & 1) {
					const auto &p = m_rowParams[size_t(r)];
					m_wantRows[size_t(r)] = {int(p.source->load()), int(p.amount->load()), int(p.quantize->load()), int(p.dest->load())};
				}
			const bool more = m_matrix.next(m_wantRows, out);
			uint32_t refused = 0;
			for (int r = 0; r < kRows; ++r)
				refused |= uint32_t(m_matrix.refused(m_wantRows, r)) << r;
			m_refused = refused;
			if (!more)
				continue;
		}
		m_nextEdit = (i + 1) % (n + 1);
		m_lastEditMs = juce::Time::getMillisecondCounter();
		send();
		return;
	}
	// All sent: a look at the unit's edit buffer, for the knobs, some 20 times a second.
	m_snapGap -= samples;
	if (kEditBuffer < 0 || m_snapGap > 0 || juce::Time::getMillisecondCounter() - m_lastEditMs.load() < 250)
		return;
	const juce::SpinLock::ScopedTryLockType l(m_snapLock);
	if (!l.isLocked())
		return;
	m_snapGap = int(m_rate * 0.05);
	Patch now;
	std::copy_n(m.main().ram().begin() + juce::jmax(0, kEditBuffer), kPatchBytes, now.begin());
	if (now != m_snap) {
		m_snap = now;
		m_snapNew = true;
		m_wantRows = rowsOf(now);
		m_matrix.setUnit(m_wantRows);
	}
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
	{
		const juce::SpinLock::ScopedTryLockType l(m_snapLock);
		if (!l.isLocked() || !m_snapNew)
			return;
		m_snapNew = false;
		now = m_snap;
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
	const auto rows = rowsOf(now);
	for (int r = 0; r < kRows; ++r) {
		if ((m_pendingRows.load() >> r) & 1)
			continue;
		const auto n = "mod" + juce::String(r + 1);
		set(n + "_src", rows[size_t(r)].source);
		set(n + "_amt", rows[size_t(r)].amount);
		set(n + "_qnt", rows[size_t(r)].quantize);
		set(n + "_dst", rows[size_t(r)].dest);
	}
	m_patchName = juce::String(nameOf(now)).trim();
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
	  m_params(*this, nullptr, "XPANDER", layout()), m_artwork(std::move(artwork)), m_pendingEdit(xpander::edit::params().size())
{
	for (auto &e : m_pendingEdit)
		e = kNoEdit;
	for (auto &v : m_ccValue)
		v = -1;
	for (const auto &p : xpander::edit::params())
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
	else {
		xpander::boot(*m);
		if (ram != nullptr)
			enableSysex(*m, m_mainRom.data());
	}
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
	m.main().setMemoryProtect(m_protect.load());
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
	auto run = [&](int to) {
		if (to <= pos)
			return;
		float *r = right != nullptr ? right + pos : scratchR + pos;
		std::array<float *, xpander::Machine::kVoices> vo{};
		for (int v = 0; v < xpander::Machine::kVoices; ++v)
			vo[size_t(v)] = voices[size_t(v)] + pos;
		m.process(left + pos, r, to - pos, anyVoice ? vo.data() : nullptr);
		pos = to;
	};
	for (const auto meta : midi) {
		run(juce::jlimit(0, n, meta.samplePosition));
		if (!takeController(meta.getMessage()))
			feedMidi(m, meta.getMessage());
	}
	sendEdit(m, n); // behind the block's own notes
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
	return {m_machine->main().ram().begin(), m_machine->main().ram().end()};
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
