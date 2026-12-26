#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace {
juce::String knobText(float v) { return juce::String(v * 10.0f, 2); }

// The knobs: parameter id, name, the Controls field, and the default rotation.
struct KnobSpec {
	const char *id, *name;
	double tr606::Controls::*field;
	float def;
};
const KnobSpec kKnobs[] = {
	{"ac_level", "Accent", &tr606::Controls::accent, 0.5f},
	{"bd_level", "Bass Drum", &tr606::Controls::bdLevel, 0.7f},
	{"sd_level", "Snare Drum", &tr606::Controls::sdLevel, 0.7f},
	{"tom_level", "L/H Tom", &tr606::Controls::tomLevel, 0.7f},
	{"cy_level", "Cymbal", &tr606::Controls::cyLevel, 0.7f},
	{"hh_level", "O/C Hihat", &tr606::Controls::hatLevel, 0.7f},
	{"volume", "Volume", &tr606::Controls::volume, 0.7f},
};

// MODE (SW4) in panel order, clockwise (docs/panel.json), and its diode code (Machine::Mode).
const char *const kModeNames[] = {"Track Write", "Track Play", "Pattern Play", "Pattern Write"};
constexpr tr606::Machine::Mode kModeCodes[] = {tr606::Machine::Mode::TrackWrite, tr606::Machine::Mode::TrackPlay,
                                               tr606::Machine::Mode::PatternPlay, tr606::Machine::Mode::PatternWrite};

// The TEMPO rotation that gives `bpm` (an end of the travel past it).
float tempoRotation(double bpm)
{
	double lo = 0, hi = 1;
	for (int k = 0; k < 60; ++k) {
		const double mid = (lo + hi) / 2;
		(tr606::TempoOsc::bpm(mid) < bpm ? lo : hi) = mid;
	}
	return float((lo + hi) / 2);
}
} // namespace

const char *const TR606Processor::kMuteIds[] = {"mute_bd", "mute_sd", "mute_lt", "mute_ht", "mute_cy", "mute_oh", "mute_ch"};
const char *const TR606Processor::kSoloIds[] = {"solo_bd", "solo_sd", "solo_lt", "solo_ht", "solo_cy", "solo_oh", "solo_ch"};
const char *const TR606Processor::kFlamIds[] = {"flam_bd", "flam_sd", "flam_lt", "flam_ht", "flam_cy", "flam_oh", "flam_ch"};
const char *const TR606Processor::kOutIds[] = {"out_bd", "out_sd", "out_lt", "out_ht", "out_cy", "out_oh", "out_ch"};
const char *const TR606Processor::kOutNames[] = {"1 BD", "2 SD", "3 LT", "4 HT", "5 CY", "6 OH", "7 CH"};

juce::AudioProcessorValueTreeState::ParameterLayout TR606Processor::createLayout()
{
	using namespace juce;
	auto number = [](const String &t) { return t.retainCharacters("-+.0123456789").getFloatValue(); };
	std::vector<std::unique_ptr<RangedAudioParameter>> p;
	for (const auto &k : kKnobs)
		p.push_back(std::make_unique<AudioParameterFloat>(
			ParameterID{k.id, 1}, k.name, NormalisableRange<float>(0.0f, 1.0f, 0.0f), k.def,
			AudioParameterFloatAttributes()
				.withStringFromValueFunction([](float v, int) { return knobText(v); })
				.withValueFromStringFunction([number](const String &t) { return jlimit(0.0f, 1.0f, number(t) / 10.0f); })));
	p.push_back(std::make_unique<AudioParameterFloat>(
		ParameterID{"tempo", 1}, "Tempo", NormalisableRange<float>(0.0f, 1.0f, 0.0f), tempoRotation(120.0),
		AudioParameterFloatAttributes()
			.withStringFromValueFunction([](float v, int) { return String(tr606::TempoOsc::bpm(v), 1) + " BPM"; })
			.withValueFromStringFunction([number](const String &t) { return tempoRotation(number(t)); })));
	p.push_back(std::make_unique<AudioParameterChoice>(ParameterID{kModeId, 1}, "Mode",
	                                                   StringArray(kModeNames, 4), 2));
	p.push_back(std::make_unique<AudioParameterChoice>(
		ParameterID{kInstrumentId, 1}, "Track / Instrument",
		StringArray{"1 AC", "2 BD", "3 SD", "4 LT", "5 HT", "6 CY", "7 OH", "8 CH"}, 0));
	p.push_back(std::make_unique<AudioParameterChoice>(ParameterID{kScaleId, 1}, "Scale", StringArray{"1", "2", "3", "4"}, 0));
	p.push_back(std::make_unique<AudioParameterBool>(ParameterID{"sync", 1}, "Sync to Host", false));
	// TR-6oh6
	for (int v = 0; v < tr606::kVoices; ++v) {
		const juce::String n = juce::String(kOutNames[v]).substring(2) + " ";
		p.push_back(std::make_unique<AudioParameterBool>(ParameterID{kMuteIds[v], 1}, n + "Mute", false));
		p.push_back(std::make_unique<AudioParameterBool>(ParameterID{kSoloIds[v], 1}, n + "Solo", false));
		p.push_back(std::make_unique<AudioParameterChoice>(ParameterID{kFlamIds[v], 1}, n + "Flam", StringArray{"Off", "Accents", "All"}, 0));
		p.push_back(std::make_unique<AudioParameterBool>(ParameterID{kOutIds[v], 1}, n + "Own Output", false));
	}
	p.push_back(std::make_unique<AudioParameterFloat>(
		ParameterID{kFlamTimeId, 1}, "Flam Time", NormalisableRange<float>(8.0f, 50.0f, 0.0f), 22.0f,
		AudioParameterFloatAttributes()
			.withStringFromValueFunction([](float v, int) { return String(v, 1) + " ms"; })
			.withValueFromStringFunction([number](const String &t) { return jlimit(8.0f, 50.0f, number(t)); })));
	p.push_back(std::make_unique<AudioParameterChoice>(ParameterID{kQualityId, 1}, "Quality", StringArray{"Eco", "HD"}, 0,
	                                                   AudioParameterChoiceAttributes().withAutomatable(false)));
	return {p.begin(), p.end()};
}

TR606Processor::TR606Processor(const juce::MemoryBlock *rom, lemus::Artwork artwork)
	: AudioProcessor([] {
		  auto b = BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true);
		  for (const char *n : kOutNames)
			  b = b.withOutput(n, juce::AudioChannelSet::mono(), false);
		  return b;
	  }()),
	  m_params(*this, nullptr, "TR606", createLayout()), m_artwork(std::move(artwork))
{
	auto get = [this](const char *id) { return m_params.getRawParameterValue(id); };
	for (const auto &k : kKnobs)
		m_knobs.push_back({k.id, k.field, get(k.id)});
	m_tempo = get("tempo");
	m_mode = get(kModeId);
	m_instrument = get(kInstrumentId);
	m_scale = get(kScaleId);
	m_sync = get("sync");
	m_volume = get("volume");
	m_flamTime = get(kFlamTimeId);
	m_quality = get(kQualityId);
	for (int v = 0; v < tr606::kVoices; ++v) {
		m_mute[size_t(v)] = get(kMuteIds[v]);
		m_solo[size_t(v)] = get(kSoloIds[v]);
		m_flam[size_t(v)] = get(kFlamIds[v]);
		m_out[size_t(v)] = get(kOutIds[v]);
	}
	m_params.addParameterListener(kQualityId, this);
	m_board.setEco(wantsEco());
	m_romOk = rom != nullptr && m_machine.setRom(static_cast<const uint8_t *>(rom->getData()), rom->getSize());
	m_machine.writeEmptyPatterns(); // a new instance's patterns are empty; a session's own RAM replaces them
	m_machine.powerOn();
	m_board.setCalibration(tr606::unitCalibration());
	m_queue.reserve(64);
	m_paintQueue.reserve(64);
	m_uiNotes.reserve(16);
}

TR606Processor::~TR606Processor()
{
	m_params.removeParameterListener(kQualityId, this);
	cancelPendingUpdate();
}

bool TR606Processor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
	const auto out = layouts.getMainOutputChannelSet();
	if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
		return false;
	for (int b = 1; b < layouts.outputBuses.size(); ++b) {
		const auto &set = layouts.outputBuses.getReference(b);
		if (!set.isDisabled() && set != juce::AudioChannelSet::mono() && set != juce::AudioChannelSet::stereo())
			return false;
	}
	return true;
}

uint16_t TR606Processor::audible() const
{
	uint16_t muted = 0, soloed = 0;
	for (int v = 0; v < tr606::kVoices; ++v) {
		if (m_mute[size_t(v)]->load() > 0.5f)
			muted |= tr606::bitOf(tr606::Voice(v));
		if (m_solo[size_t(v)]->load() > 0.5f)
			soloed |= tr606::bitOf(tr606::Voice(v));
	}
	constexpr uint16_t all = (1u << tr606::kVoices) - 1;
	return uint16_t((soloed ? soloed : all) & ~muted);
}

// QUALITY moved: a board for it, built and settled here (it takes a moment) while the old one plays
// on, then put in its place between two blocks.
void TR606Processor::applyQuality()
{
	if (m_board.eco() == wantsEco())
		return;
	tr606::VoiceBoard next;
	next.setEco(wantsEco());
	next.setControls(currentControls());
	next.setOutputs(m_board.outputs());
	next.prepare(m_rate);
	next.setCalibration(calibrationFor(service()));
	const juce::ScopedLock sl(getCallbackLock());
	std::swap(m_board, next);
	m_asleep = false;
}

void TR606Processor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
	m_rate = sampleRate;
	m_lastControls = currentControls();
	m_board.setControls(m_lastControls);
	m_board.setEco(wantsEco());
	m_board.prepare(sampleRate);
	m_trigWas = false;
	m_flamWait = m_flamPulse = 0;
	m_flamNext = m_flamBits = m_midiFlam = 0;
	m_asleep = false;
	m_midiPulse = 0;
	m_midiBits = 0;
	m_tclk.assign(size_t(std::max(1, samplesPerBlock)), 0);
	m_heldFirst = m_heldCount = 0;
	m_samples = 0;
	m_latency = juce::roundToInt(kLatencySeconds * sampleRate);
	setLatencySamples(m_latency);
}

tr606::Controls TR606Processor::currentControls() const
{
	tr606::Controls c;
	for (const auto &k : m_knobs)
		c.*(k.field) = double(k.value->load());
	return c;
}

void TR606Processor::applyPanelSwitches()
{
	m_machine.setMode(kModeCodes[juce::jlimit(0, 3, int(m_mode->load()))]);
	m_machine.setInstrument(juce::jlimit(0, 7, int(m_instrument->load())));
	m_machine.setPrescale(juce::jlimit(0, 3, int(m_scale->load())));
}

void TR606Processor::setKey(int key, bool down)
{
	const juce::SpinLock::ScopedLockType lock(m_queueLock);
	m_queue.push_back({key, down});
}

void TR606Processor::paintStep(int step, bool on)
{
	const juce::SpinLock::ScopedLockType lock(m_queueLock);
	m_paintQueue.push_back({juce::jlimit(0, 15, step), on});
}

juce::String TR606Processor::patternName(int pattern, int count)
{
	if (pattern < 0)
		return {};
	const int n = (pattern & 15) + 1;
	return (pattern < 16 ? "I-" : "II-") + juce::String(n) + (count > 1 ? "-" + juce::String(n + count - 1) : juce::String());
}

// Running, the pattern the firmware plays. Stopped in a pattern mode, the one whose step LED flashes.
// A chain (stopped, or in PATTERN PLAY) has its patterns' LEDs lit, two to four in a row in a block of
// four, the first one or the one playing flashing (checked with the ROM: tr606plugintest).
int TR606Processor::selectedPattern(bool run, bool power, double ms)
{
	if (!m_romOk || !power)
		return m_selected;
	const int mode = int(m_mode->load());
	const bool shown = (mode == 2 || (mode == 3 && !run)) && !m_machine.key(tr606::Machine::Key::Bar); // the LEDs show patterns
	// How much of the last while (since the last key at most) each LED was lit: a steady one all of it, a
	// flashing one half, the light that runs across while the pattern plays a sixteenth.
	m_ledsMs = shown ? m_ledsMs + ms : 0;
	int first = -1, last = -1, count = 0;
	for (int k = 0; k < 16; ++k) {
		auto &lit = m_ledLit[size_t(k)];
		lit = shown ? lit + ((m_machine.stepLed(k) > 0.4f ? 1.0 : 0.0) - lit) * ms / std::min(m_ledsMs, 1000.0) : 0.0;
		if (lit > 0.25) {
			first = first < 0 ? k : first;
			last = k;
			++count;
		}
	}
	const bool row = m_ledsMs > 650 && count > 0 && last - first == count - 1 && first / 4 == last / 4;
	const int group = m_machine.groupLed(1) > 0.5f ? 16 : 0;
	if (run) {
		if (m_machine.playedPattern() >= 0)
			m_selected = m_machine.playedPattern();
	} else if (row) {
		if (count == 1 || (m_selected & 16) != group || (m_selected & 15) < first || (m_selected & 15) > last)
			m_selected = first | group;
	}
	const int at = m_selected - group;
	const bool chain = shown && row && count > 1 && at >= first && at <= last;
	if (chain || !shown || row) {
		m_chainFirst = chain ? first | group : m_selected;
		m_chain = chain ? count : 1;
	}
	return m_selected;
}

TR606Processor::MidiPrint TR606Processor::midiPrint(int pattern, int count) const
{
	MidiPrint out;
	if (pattern < 0 || pattern + count > 32)
		return out;
	const auto ram = [&] {
		const juce::ScopedLock sl(getCallbackLock());
		return m_machine.ram();
	}();
	constexpr int kQuarter = 480;
	const int notes[tr606::kVoices] = {36, 38, 43, 50, 49, 46, 42};
	const uint16_t heard = audible();
	out.name = "TR-6oh6 " + patternName(pattern, count);
	juce::MidiMessageSequence track;
	track.addEvent(juce::MidiMessage::textMetaEvent(3, out.name), 0);
	int at = 0;
	for (int c = 0; c < count; ++c) {
		const auto p = tr606::Machine::pattern(ram, pattern + c);
		const int step = kQuarter / (p.scale == 1 ? 4 : p.scale == 2 ? 8 : p.scale == 3 ? 3 : 6);
		for (int s = 0; s <= p.last; ++s, at += step) {
			const uint16_t bits = p.steps[size_t(s)];
			const bool accent = (bits & tr606::kBitAC) != 0;
			for (int v = 0; v < tr606::kVoices; ++v) {
				if (!(bits & heard & tr606::bitOf(tr606::Voice(v))))
					continue;
				const int flam = int(m_flam[size_t(v)]->load() + 0.5f);
				const int note = notes[v] + (flam == 2 || (flam == 1 && accent) ? kFlamNotes : 0);
				track.addEvent(juce::MidiMessage::noteOn(1, note, juce::uint8(accent ? 112 : 80)), at);
				track.addEvent(juce::MidiMessage::noteOff(1, note), at + step / 2);
				++out.notes;
			}
		}
	}
	track.sort();
	track.addEvent(juce::MidiMessage::endOfTrack(), at); // the whole length, the last step's rest too
	juce::MidiFile f;
	f.setTicksPerQuarterNote(kQuarter);
	f.addTrack(track);
	juce::MemoryOutputStream mo(out.file, false);
	f.writeTo(mo, 0);
	return out;
}

void TR606Processor::setRam(const std::vector<uint8_t> &ram)
{
	m_machine.setRam(ram.data(), ram.size());
	m_machine.powerOn();
}

std::vector<uint8_t> TR606Processor::ram() const
{
	return {m_machine.ram().begin(), m_machine.ram().end()};
}

void TR606Processor::playNote(int note, int velocity)
{
	const juce::SpinLock::ScopedLockType lock(m_uiNoteLock);
	m_uiNotes.push_back({note, velocity});
}

uint16_t TR606Processor::noteVoice(int note)
{
	using namespace tr606;
	switch (note) {
	case 35: case 36: return kBitBD;
	case 37: case 38: case 40: return kBitSD;
	case 41: case 43: case 45: return kBitLT; // the floor toms and low tom
	case 47: case 48: case 50: return kBitHT; // low-mid, hi-mid and high tom
	case 49: case 51: case 52: case 55: case 57: case 59: return kBitCY;
	case 46: return kBitOH;
	case 42: case 44: return kBitCH;
	default: return 0;
	}
}

void TR606Processor::handleMidi(const juce::MidiMessage &m)
{
	if (m.isNoteOn()) {
		uint16_t bit = noteVoice(m.getNoteNumber());
		const bool flam = bit == 0;
		if (flam) // two octaves up: the drum with a flam
			bit = m.getNoteNumber() >= 36 + kFlamNotes ? noteVoice(m.getNoteNumber() - kFlamNotes) : uint16_t(0);
		if (bit == 0)
			return;
		// notes in the same sample share one trigger, as voices on one step do
		if (m_midiPulse < int(kTriggerSeconds * m_rate) - 1)
			m_midiBits = m_midiFlam = 0;
		m_midiBits |= bit;
		if (flam)
			m_midiFlam |= bit;
		if (m.getVelocity() >= kAccentVelocity)
			m_midiBits |= tr606::kBitAC;
		m_midiPulse = std::max(1, int(kTriggerSeconds * m_rate));
	} else if (m.isController() && m.getControllerNumber() == 7) {
		if (auto *p = m_params.getParameter("volume"))
			p->setValueNotifyingHost(float(m.getControllerValue()) / 127.0f);
	}
}

void TR606Processor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
	const juce::ScopedLock sl(getCallbackLock());
	if (isSuspended()) {
		buffer.clear();
		midi.clear();
		return;
	}
	juce::ScopedNoDenormals noDenormals;
	const int n = buffer.getNumSamples();
	const int channels = buffer.getNumChannels();
	if (int(m_tclk.size()) < n)
		m_tclk.resize(size_t(n));

	const auto controls = currentControls();
	{
		bool changed = false;
		for (const auto &k : m_knobs)
			changed = changed || controls.*(k.field) != m_lastControls.*(k.field);
		if (changed) {
			m_board.setControls(controls);
			m_lastControls = controls;
			m_asleep = false;
		}
	}
	m_machine.setIntClock(m_intSeconds.load());
	m_machine.setCpuClock(m_cpuHz.load());
	m_osc.setFixedOhms(m_tempoFixed.load());
	const bool power = powered();
	if (power && !m_wasPowered) {
		// switched on: the CPU from reset with the RAM as it was, the run flip-flop cleared, the
		// voice board from discharged capacitors
		m_machine.powerOn();
		m_board.coldStart();
		m_asleep = false;
		m_runFF = false;
		m_midiPulse = 0;
		m_midiBits = 0;
		m_flamWait = m_flamPulse = 0;
		m_board.setLines(false, 0);
	}
	m_wasPowered = power;

	// Transport: with SYNC on and the host playing, the host is the DIN sync source.
	bool hostPlaying = false;
	const double tempo = m_tempo->load();
	double ppq = 0, bpm = m_osc.bpmAt(tempo);
	const bool syncOn = m_sync->load() > 0.5f;
	if (auto *ph = getPlayHead())
		if (auto pos = ph->getPosition()) {
			hostPlaying = pos->getIsPlaying();
			if (auto p = pos->getPpqPosition())
				ppq = *p;
			if (auto b = pos->getBpm(); b && syncOn)
				bpm = *b;
		}
	const bool synced = power && syncOn && hostPlaying;
	const double perSample = bpm / 60.0 / m_rate; // quarters
	const double irqSamples = m_intSeconds.load() * m_rate; // TM-1: the firmware's polling
	const int syncGap = int(std::ceil(kSyncGap * irqSamples));
	const auto syncRestart = [this, irqSamples] {
		m_syncRun = m_syncClock = m_syncLine = false;
		m_syncLineFor = 1 << 20;
		m_syncStopLeft = std::max(0, int(kSyncStop * irqSamples) - m_runLowSamples);
	};
	if (synced && !m_hostWasPlaying) {
		m_runFF = false; // the host takes over; RUN/STOP runs the unit again afterwards
		syncRestart();
	} else if (synced) {
		// The host moved (a jump, or it stopped calling for a while): if the song's 16ths no longer
		// fall where the clock had them, start again, as a master does that sends stop, the new
		// position and continue. A loop of whole 16ths goes on without a break, the clocks counted
		// on from the new place.
		const double moved = ppq - m_syncExpected, in16ths = moved * 4;
		if (std::abs(moved) > 0.01) {
			if (std::abs(in16ths - std::round(in16ths)) > 0.02) {
				m_runLowSamples = 0;
				syncRestart();
			} else {
				m_syncNext += 6 * std::llround(in16ths);
			}
		}
	} else {
		m_syncRun = m_syncClock = m_syncLine = false;
		m_syncLineFor = 1 << 20;
	}
	m_syncExpected = ppq + n * perSample;
	m_hostWasPlaying = synced;

	{
		const juce::SpinLock::ScopedLockType lock(m_queueLock);
		for (const auto &e : m_queue) {
			if (e.key != Tap)
				m_ledsMs = 0; // the LEDs from here on
			using K = tr606::Machine::Key;
			if (e.key >= Step1 && e.key < Step1 + 16)
				m_machine.setStepKey(e.key - Step1, e.down);
			else if (e.key == Clear)
				m_machine.setKey(K::Clear, e.down);
			else if (e.key == Function)
				m_machine.setKey(K::Bar, e.down);
			else if (e.key == Group)
				m_machine.setKey(K::Group, e.down);
			else if (e.key == Tap)
				m_tapDown = e.down;
			else if (e.key == RunStop && e.down && !synced && m_romOk && power)
				m_runFF = !m_runFF;
		}
		m_queue.clear();
	}
	applyPanelSwitches();
	const bool run = synced || m_runFF;
	const double blockMs = 1000.0 * n / m_rate;
	const int pattern = selectedPattern(run, power, blockMs);
	const bool writing = m_romOk && power && run && int(m_mode->load()) == 3 && m_machine.playedPattern() >= 0;
	static constexpr uint16_t kPositions[8] = {tr606::kBitAC, tr606::kBitBD, tr606::kBitSD, tr606::kBitLT,
	                                           tr606::kBitHT, tr606::kBitCY, tr606::kBitOH, tr606::kBitCH};
	const uint16_t instrument = kPositions[m_machine.instrument()];
	{ // the steps drawn with the mouse
		const juce::SpinLock::ScopedLockType lock(m_queueLock);
		if (writing && !m_paintQueue.empty()) {
			const int last = tr606::Machine::pattern(m_machine.ram(), pattern).last;
			for (const auto &q : m_paintQueue)
				if (q.step <= last)
					m_machine.setStep(pattern, q.step, instrument, q.on);
		}
		m_paintQueue.clear();
	}
	{
		const juce::SpinLock::ScopedLockType lock(m_uiNoteLock);
		if (power)
			for (const auto &[note, velocity] : m_uiNotes)
				handleMidi(juce::MidiMessage::noteOn(10, note, juce::uint8(juce::jlimit(1, 127, velocity))));
		m_uiNotes.clear();
	}

	auto *out = buffer.getWritePointer(0);
	// the drums' own outputs: OUT on, and that output on in the host
	std::array<float *, tr606::kVoices> own{}, ownAt{};
	{
		uint16_t live = 0;
		for (int v = 0; v < tr606::kVoices; ++v)
			if (auto *bus = getBus(false, 1 + v); bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() > 0
			    && getChannelIndexInProcessBlockBuffer(false, 1 + v, 0) < channels) {
				own[size_t(v)] = getBusBuffer(buffer, false, 1 + v).getWritePointer(0);
				if (m_out[size_t(v)]->load() > 0.5f)
					live |= tr606::bitOf(tr606::Voice(v));
			}
		if (live != m_board.outputs()) {
			m_board.setOutputs(live);
			m_asleep = false;
		}
		m_outputsLive = live;
	}
	const auto renderTo = [&](int from, int to) {
		if (m_asleep) {
			juce::FloatVectorOperations::clear(out + from, to - from);
			for (auto *o : own)
				if (o != nullptr)
					juce::FloatVectorOperations::clear(o + from, to - from);
			return;
		}
		for (size_t v = 0; v < own.size(); ++v)
			ownAt[v] = own[v] != nullptr ? own[v] + from : nullptr;
		m_board.render(out + from, to - from, m_tclk.data() + from, ownAt.data());
	};
	const uint16_t heard = uint16_t(audible() | tr606::kBitAC);
	uint16_t flamAll = 0, flamAccent = 0;
	for (int v = 0; v < tr606::kVoices; ++v) {
		const int f = int(m_flam[size_t(v)]->load() + 0.5f);
		(f == 2 ? flamAll : flamAccent) |= f > 0 ? tr606::bitOf(tr606::Voice(v)) : uint16_t(0);
	}
	const int flamSamples = std::max(1, int(double(m_flamTime->load()) * 0.001 * m_rate)), pulseSamples = std::max(1, int(kTriggerSeconds * m_rate));
	auto midiIt = midi.cbegin();
	int done = 0;
	uint16_t lastData = 0xffff;
	bool lastTrig = false;
	for (int i = 0; i < n; ++i) {
		while (midiIt != midi.cend() && (*midiIt).samplePosition <= i) {
			const auto m = (*midiIt).getMessage();
			if (m.isNoteOn() && m_heldCount < int(m_held.size())) {
				// held back by the latency, as the CPU's steps are late (kLatencySeconds)
				m_held[size_t((m_heldFirst + m_heldCount++) % int(m_held.size()))] = {
				    m_samples + i + m_latency, juce::uint8(m.getNoteNumber()), m.getVelocity()};
			} else if (power) {
				handleMidi(m);
			}
			++midiIt;
		}
		while (m_heldCount > 0 && m_held[size_t(m_heldFirst)].due <= m_samples + i) {
			const auto h = m_held[size_t(m_heldFirst)];
			m_heldFirst = (m_heldFirst + 1) % int(m_held.size());
			--m_heldCount;
			if (power)
				handleMidi(juce::MidiMessage::noteOn(10, h.note, h.velocity));
		}
		// The internal oscillator runs while stopped and while synced: its TP-3 clocks the CPU on
		// its own; its output reaches the open hat's shut-off either way.
		const bool tp3 = power && m_osc.advance(1.0 / m_rate, tempo);
		m_tclk[size_t(i)] = power && m_osc.pulsed() ? 1 : 0;
		bool clock = tp3;
		if (synced) {
			const double at = ppq + i * perSample, phase = at * 24.0;
			const auto songClock = int64_t(std::floor(phase)); // the song's clock now
			const bool high = phase - std::floor(phase) < 0.5;
			if (m_syncStopLeft > 0) {
				--m_syncStopLeft;
			} else if (!m_syncRun) {
				m_syncRun = true;
				m_syncSinceRun = 0;
			}
			if (m_syncRun && !m_syncClock) {
				// the first clock: that of the 16th the song is in, unless it is in its last clock
				const int64_t first = int64_t(std::floor(at * 4)) * 6;
				if (m_syncSinceRun >= syncGap && songClock - first >= 0 && songClock - first < kSyncLate) {
					m_syncClock = true;
					m_syncNext = first;
				}
				++m_syncSinceRun;
			}
			if (m_syncClock) {
				// each of the song's clocks once: up at its own time, or once the line has been low long
				// enough for the firmware to have seen it, and down with the song's, or sooner for the next
				m_syncLineFor = std::min(m_syncLineFor + 1, 1 << 20);
				if (!m_syncLine && m_syncNext <= songClock && m_syncLineFor >= syncGap) {
					m_syncLine = true;
					m_syncLineFor = 0;
					++m_syncNext;
				} else if (m_syncLine && m_syncLineFor >= syncGap && (!high || songClock != m_syncNext - 1)) {
					m_syncLine = false;
					m_syncLineFor = 0;
				}
			}
			clock = m_syncClock && m_syncLine;
		}
		const bool runLine = synced ? m_syncRun : run;
		m_runLowSamples = runLine ? 0 : std::min(m_runLowSamples + 1, 1 << 20);
		if (m_romOk && power) {
			using S = tr606::Machine::Status;
			m_machine.setStatus(S::Run, runLine);
			m_machine.setStatus(S::Clock, clock);
			m_machine.setStatus(S::Tap, m_tapDown);
			m_machine.tick(m_rate);
		}
		// the lines the voice board sees: the CPU's ports; a MIDI note's own trigger takes them over
		// for its pulse with its voices' lines (between steps the CPU leaves the CY and HT lines high,
		// which a trigger would play), keeping the CPU's step if it fires one at the same time
		// without the ROM, the lines a stopped CPU holds: PE and PF at 0xC (docs/firmware.md, Timing)
		constexpr uint16_t kIdleLines = tr606::kBitCY | tr606::kBitHT | tr606::kBitBD | tr606::kBitAC;
		uint16_t data = !power ? 0 : m_romOk ? m_machine.instrumentData() : kIdleLines;
		bool trig = m_romOk && power && m_machine.triggerLevel();
		if (m_midiPulse > 0) {
			data = uint16_t(m_midiBits | (trig ? data : 0));
			trig = true;
		}
		if (trig)
			data &= heard;
		if (trig && !m_trigWas) { // a hit: the lamps, and a flam's second one to come
			for (int v = 0; v < tr606::kVoices; ++v)
				if (data & (1u << v))
					m_hits[size_t(v)].fetch_add(1, std::memory_order_relaxed);
			uint16_t flam = uint16_t(data & (flamAll | (data & tr606::kBitAC ? flamAccent : 0) | (m_midiPulse > 0 ? m_midiFlam : 0)));
			if (flam != 0) {
				m_flamNext = uint16_t(flam | (data & tr606::kBitAC));
				m_flamWait = flamSamples;
			}
		}
		m_trigWas = trig;
		if (m_midiPulse > 0 && --m_midiPulse == 0)
			m_midiBits = m_midiFlam = 0;
		if (m_flamWait > 0 && --m_flamWait == 0 && power) {
			m_flamBits = uint16_t(m_flamNext & heard);
			m_flamPulse = pulseSamples;
		}
		if (m_flamPulse > 0) {
			data = uint16_t(m_flamBits | (trig ? data : 0));
			trig = true;
			--m_flamPulse;
		}
		if (data != lastData || trig != lastTrig) {
			if (i > done) {
				renderTo(done, i);
				done = i;
			}
			m_board.setLines(trig, data);
			if (trig)
				m_asleep = false;
			lastData = data;
			lastTrig = trig;
		}
	}
	if (n > done)
		renderTo(done, n);
	m_samples += n;
	if (!power || m_outGain < 1.0f) {
		const float target = power ? 1.0f : 0.0f, stepGain = float(1.0 / (0.005 * m_rate));
		for (int i = 0; i < n; ++i) {
			m_outGain = target > m_outGain ? std::min(target, m_outGain + stepGain) : std::max(target, m_outGain - stepGain);
			out[i] *= m_outGain;
			for (auto *o : own)
				if (o != nullptr)
					o[i] *= m_outGain;
		}
	}
	// Sleep once nothing on the board is running.
	if (!m_asleep && m_midiPulse == 0 && m_flamWait == 0 && m_flamPulse == 0 && !lastTrig && m_board.asleep())
		m_asleep = true;
	const int mainChannels = getBus(false, 0) != nullptr ? getBus(false, 0)->getNumberOfChannels() : channels;
	for (int ch = 1; ch < std::min(mainChannels, channels); ++ch)
		buffer.copyFrom(ch, 0, buffer, 0, 0, n);
	for (int v = 0; v < tr606::kVoices; ++v) // an output the host has as stereo: the same on both sides
		if (own[size_t(v)] != nullptr && getBus(false, 1 + v)->getNumberOfChannels() > 1) {
			auto b = getBusBuffer(buffer, false, 1 + v);
			b.copyFrom(1, 0, b, 0, 0, n);
		}

	Snapshot s;
	for (int k = 0; k < 16; ++k)
		s.steps[size_t(k)] = m_romOk && power ? m_machine.stepLed(k) : 0.0f;
	for (int g = 0; g < 2; ++g)
		s.groups[size_t(g)] = m_romOk && power ? m_machine.groupLed(g) : 0.0f;
	s.run = run && power ? 1.0f : 0.0f;
	for (int k = 0; k < tr606::kSections; ++k)
		s.sections[size_t(k)] = m_asleep || !power ? 0.0f : float(std::abs(m_board.sectionOut(tr606::Section(k))));
	s.running = run && power;
	s.power = power;
	s.synced = synced;
	s.bpm = bpm;
	s.pattern = pattern;
	s.chainFirst = m_chainFirst;
	s.chain = m_chain;
	s.writing = writing;
	if (writing) {
		const auto p = tr606::Machine::pattern(m_machine.ram(), pattern);
		s.last = p.last;
		for (int k = 0; k < 16; ++k)
			if (p.steps[size_t(k)] & instrument)
				s.written |= uint16_t(1 << k);
	}
	const juce::SpinLock::ScopedLockType lock(m_snapLock);
	m_snap = s;
}

TR606Processor::Snapshot TR606Processor::snapshot() const
{
	const juce::SpinLock::ScopedLockType lock(m_snapLock);
	return m_snap;
}

juce::AudioProcessorEditor *TR606Processor::createEditor()
{
	return new TR606Editor(*this);
}

void TR606Processor::getStateInformation(juce::MemoryBlock &destData)
{
	auto state = m_params.copyState();
	state.setProperty("model", m_modelVersion, nullptr);
	const auto board = [this] {
		const juce::ScopedLock sl(getCallbackLock()); // between blocks
		return m_machine.saveState();
	}();
	state.setProperty("machine", juce::Base64::toBase64(board.data(), board.size()), nullptr);
	{
		const auto sv = service();
		juce::ValueTree t("SERVICE");
		for (int i = 0; i < tr606::service::kTrims; ++i)
			t.setProperty(tr606::service::kTrimDefs[i].ref, sv.trims[size_t(i)], nullptr);
		state.appendChild(t, nullptr);
	}
	if (auto xml = state.createXml())
		copyXmlToBinary(*xml, destData);
}

void TR606Processor::setStateInformation(const void *data, int sizeInBytes)
{
	auto xml = getXmlFromBinary(data, sizeInBytes);
	if (!xml || !xml->hasTagName(m_params.state.getType()))
		return;
	auto tree = juce::ValueTree::fromXml(*xml);
	const juce::String machine = tree.getProperty("machine").toString();
	tree.removeProperty("machine", nullptr);
	m_modelVersion = juce::jlimit(1, kModelVersion, int(tree.getProperty("model", kModelVersion)));
	tree.removeProperty("model", nullptr);
	tr606::service::Settings sv; // a session saved without SERVICE: the factory's trims
	if (auto t = tree.getChildWithName("SERVICE"); t.isValid()) {
		for (int i = 0; i < tr606::service::kTrims; ++i)
			sv.trims[size_t(i)] = juce::jlimit(0.0, 1.0, double(t.getProperty(tr606::service::kTrimDefs[i].ref, sv.trims[size_t(i)])));
		tree.removeChild(t, nullptr);
	}
	m_params.replaceState(tree);
	if (standaloneApp()) // the app has no transport for SYNC to follow: a state from a DAW loads with it off
		if (auto *sync = m_params.getParameter("sync"))
			sync->setValueNotifyingHost(0.0f);
	setService(sv);
	// A session loads as a 606 that has been on a while: the board as it was saved, CPU included.
	juce::MemoryOutputStream mo;
	if (machine.isNotEmpty() && juce::Base64::convertFromBase64(mo, machine)) {
		const auto *p = static_cast<const uint8_t *>(mo.getData());
		const juce::ScopedLock sl(getCallbackLock());
		if (m_machine.loadState(std::vector<uint8_t>(p, p + mo.getDataSize())))
			m_runFF = false;
	}
}

tr606::Calibration TR606Processor::calibrationFor(const tr606::service::Settings &s)
{
	auto c = tr606::unitCalibration();
	c.tm3 = s.trims[tr606::service::TM3];
	return c;
}

namespace {
bool sameCalibration(const tr606::Calibration &a, const tr606::Calibration &b)
{
	return a.metalHz == b.metalHz && a.metalDuty == b.metalDuty && a.noiseRms == b.noiseRms && a.tm3 == b.tm3 &&
	       a.lateCymbal == b.lateCymbal && a.lateNoise == b.lateNoise && a.parts == b.parts;
}
} // namespace

void TR606Processor::setService(const tr606::service::Settings &in)
{
	using namespace tr606::service;
	const auto &s = in;
	const auto cal = calibrationFor(s);
	// the clocks: at their factory trims exactly the constants the board has always run at
	m_intSeconds.store(s.trimOff(TM1) ? intClockSeconds(s.trims[TM1]) : tr606::Machine::kIrqSeconds);
	m_cpuHz.store(s.trimOff(T1) ? cpuHz(s.trims[T1]) : kCpuHz);
	m_tempoFixed.store(s.trimOff(TM2) ? tempoFixedOhms(s.trims[TM2]) : tr606::TempoOsc::kFixedOhms);
	const juce::ScopedLock sl(getCallbackLock());
	m_service = s;
	if (!sameCalibration(cal, m_board.calibration())) {
		m_board.setCalibration(cal);
		m_asleep = false;
	}
}

tr606::service::Settings TR606Processor::service() const
{
	const juce::ScopedLock sl(getCallbackLock());
	return m_service;
}

double TR606Processor::trimReading(int trim) const
{
	using namespace tr606::service;
	switch (trim) {
	case TM1: return m_intSeconds.load();
	case TM2: return tp3FastSeconds(m_tempoFixed.load());
	case TM3: {
		const juce::ScopedLock sl(getCallbackLock());
		return m_board.tp4Rms();
	}
	default: return 1.0 / m_cpuHz.load();
	}
}
