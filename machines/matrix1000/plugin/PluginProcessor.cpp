#include "PluginProcessor.h"
#include "PluginEditor.h"

#include "matrix1000/core/warm.h"

#include <chrono>
#include <mutex>

namespace {

constexpr int kRamSize = matrix1000::Board::kRamSize;

// One warm-up at a time in the process: other instances wait for its result.
std::mutex g_warmMutex;

// Whether the firmware has a use for a system exclusive message (its bytes after F0): Oberheim's own,
// and the universal Device Inquiry (7E, channel, 06 01).
bool firmwareTakes(const uint8_t *d, int n)
{
	return n >= 1 && (d[0] == 0x10 || (n == 4 && d[0] == 0x7e && d[2] == 0x06 && d[3] == 0x01));
}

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

juce::AudioProcessorValueTreeState::ParameterLayout Matrix1000Processor::layout()
{
	juce::AudioProcessorValueTreeState::ParameterLayout l;
	const auto attrs = juce::AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return juce::String(v, 2); });
	l.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID("volume", 1), "Volume", juce::NormalisableRange<float>(0.0f, 10.0f),
	                                                  8.0f, attrs));
	using namespace matrix1000::edit;
	auto choices = [](const char *const *c) {
		juce::StringArray a;
		for (; *c != nullptr; ++c)
			a.add(*c);
		return a;
	};
	for (const auto &p : kParams) {
		if (p.choices != nullptr)
			l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID(p.id, 1), p.name, choices(p.choices), 0));
		else
			l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID(p.id, 1), p.name, p.min, p.max, p.min < 0 ? 0 : p.min));
	}
	for (int i = 1; i <= kMatrixSlots; ++i) {
		const auto n = juce::String(i);
		l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mod" + n + "_src", 1), "Mod " + n + " Source", choices(kSource), 0));
		l.add(std::make_unique<juce::AudioParameterInt>(juce::ParameterID("mod" + n + "_amt", 1), "Mod " + n + " Amount", -63, 63, 0));
		l.add(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID("mod" + n + "_dst", 1), "Mod " + n + " Destination", choices(kDest), 0));
	}
	return l;
}

// ---- UNIT 1000 -------------------------------------------------------------------------------

namespace {
juce::uint32 nowMs() { return juce::Time::getMillisecondCounter(); }
} // namespace

void Matrix1000Processor::parameterChanged(const juce::String &id, float value)
{
	if (m_syncing && juce::MessageManager::existsAndIsCurrentThread())
		return; // set from the firmware's own dump: nothing to send back
	using namespace matrix1000::edit;
	m_lastEditMs = nowMs();
	if (id.startsWith("mod")) {
		const int slot = id.fromFirstOccurrenceOf("mod", false, false).getIntValue() - 1;
		if (slot >= 0 && slot < kMatrixSlots)
			m_pendingSlot[size_t(slot)] = true;
		return;
	}
	for (int i = 0; i < kNumParams; ++i)
		if (id == kParams[i].id) {
			m_pendingEdit[size_t(i)] = juce::jlimit(kParams[i].min, kParams[i].max, juce::roundToInt(value));
			return;
		}
}

void Matrix1000Processor::readPatch() { m_pendingRead = true; }

// One waiting edit (or the patch request) into MIDI IN, when the line is idle and the firmware has had
// a moment with the last one. Intermediate values of a moving knob are skipped: only the latest goes.
void Matrix1000Processor::sendPendingEdit(matrix1000::Machine &m)
{
	using namespace matrix1000::edit;
	// After a RANDOM roll, edits go out back to back, as an editor sends a patch (the unit buffers
	// them); otherwise one at a time on an idle line.
	if (m_burst.load() > 0) {
		m_burst.fetch_sub(1);
		for (int k = 0; k < 10 && m.board().midiInPending() + m.board().midiInFirmware() < 64; ++k)
			if (!sendOneEdit(m, false))
				break; // all sent
		return;
	}
	// Only once the firmware has acted on everything it was sent: more would pile up in its buffer, and
	// the voices stand still until it is through them. Under a constant stream of the host's MIDI, an
	// edit goes in every 50 ms at least.
	const auto &b = m.board();
	if (!b.midiDigested() && (m_editGap > 0 || b.midiInPending() + b.midiInFirmware() > 64))
		return;
	sendOneEdit(m, true);
}

bool Matrix1000Processor::sendOneEdit(matrix1000::Machine &m, bool request)
{
	using namespace matrix1000::edit;
	auto send = [&](std::initializer_list<uint8_t> bytes) {
		for (const auto b : bytes)
			m.board().midiIn(b);
		m_editGap = int(m_rate * 0.05);
	};
	const int total = kNumParams + kMatrixSlots;
	for (int k = 0; k < total; ++k) {
		const int i = (m_nextEdit + k) % total;
		if (i < kNumParams) {
			const int v = m_pendingEdit[size_t(i)].exchange(kNoEdit);
			if (v == kNoEdit)
				continue;
			send({0xf0, 0x10, 0x06, 0x06, uint8_t(kParams[i].number), to7(v), 0xf7});
			m.board().hurryMidi();
		} else {
			const int slot = i - kNumParams;
			if (!m_pendingSlot[size_t(slot)].exchange(false))
				continue;
			const auto n = juce::String(slot + 1);
			const int src = int(m_params.getRawParameterValue("mod" + n + "_src")->load());
			const int amt = int(m_params.getRawParameterValue("mod" + n + "_amt")->load());
			const int dst = int(m_params.getRawParameterValue("mod" + n + "_dst")->load());
			send({0xf0, 0x10, 0x06, 0x0b, uint8_t(slot), uint8_t(src), to7(amt), uint8_t(dst), 0xf7});
			m.board().hurryMidi();
		}
		m_nextEdit = (i + 1) % total;
		return true;
	}
	// Nothing to edit: the patch request, if one is wanted.
	if (request && m_pendingRead.exchange(false)) {
		m_awaitingDump.fetch_add(1);
		send({0xf0, 0x10, 0x06, 0x04, 0x04, 0x00, 0xf7});
		return true;
	}
	return false;
}

// ---- PRESETS -------------------------------------------------------------------------------------

void Matrix1000Processor::queueTimed(std::vector<uint8_t> bytes, double gap)
{
	const juce::SpinLock::ScopedLockType l(m_queueLock);
	m_script.push_back({std::move(bytes), gap});
}

void Matrix1000Processor::loadPatch(const matrix1000::presets::Patch &p)
{
	// 275 bytes: 88 ms at MIDI speed, and a moment for the firmware to set the voices.
	queueTimed(matrix1000::presets::sysex(p, 0x0d, 0), 0.12);
	m_lastEditMs = 0;
	// The knobs follow, once everything queued (a patch number being typed too) has gone out.
	double queued = 0.0;
	{
		const juce::SpinLock::ScopedLockType l(m_queueLock);
		for (const auto &t : m_script)
			queued += t.gap;
	}
	m_readAt = juce::Time::getMillisecondCounter() + juce::uint32(400 + queued * 1000.0);
}

void Matrix1000Processor::selectUnitPatch(int number)
{
	if (number < 0 || number > 999)
		return;
	const int digits[] = {number / 100, (number / 10) % 10, number % 10};
	{
		const juce::SpinLock::ScopedLockType l(m_queueLock);
		for (const int d : digits) {
			m_script.push_back({{}, 0.06, d, true});  // pressed long enough for the panel scan
			m_script.push_back({{}, 0.06, d, false});
		}
	}
	m_lastEditMs = 0;
	m_readAt = juce::Time::getMillisecondCounter() + 700; // the knobs follow
	m_programChanged = false;
}

void Matrix1000Processor::storePatch(int slot, const matrix1000::presets::Patch &p)
{
	if (slot < 0 || slot > 199)
		return;
	// As a librarian sends it (core/warm.cpp, the factory banks): Set Bank, the patch, bank unlocked.
	queueTimed({0xf0, 0x10, 0x06, 0x0a, uint8_t(slot / 100), 0xf7}, 0.05);
	queueTimed(matrix1000::presets::sysex(p, 0x01, uint8_t(slot % 100)), 0.1);
	queueTimed({0xf0, 0x10, 0x06, 0x0c, 0xf7}, 0.05);
	m_library.unitPatches[size_t(slot)] = p;
	m_library.unitKnown[size_t(slot)] = true;
	m_library.unitNames[size_t(slot)] = matrix1000::presets::nameOf(p);
	m_library.saveUnit();
}

void Matrix1000Processor::fetchPatch(std::function<void(const matrix1000::presets::Patch &)> done)
{
	m_onDump = std::move(done);
	readPatch();
}

void Matrix1000Processor::scanUnit()
{
	if (!m_romOk || m_scanning.load() || m_warming.load())
		return;
	if (m_scanThread.joinable())
		m_scanThread.join();
	const auto r = ram();
	if (r.empty())
		return;
	m_scanning = true;
	m_cancelScan = false;
	m_scanProgress = 0.0f;
	// A copy of the unit, run without its voices: Set Bank, then a request for each patch (F0 10 06 04
	// 01 <n> F7), its answer read off MIDI OUT. The unit that plays is not touched.
	m_scanThread = std::thread([this, r] {
		auto copy = newMachine(&r);
		auto result = std::make_shared<std::array<std::pair<bool, matrix1000::presets::Patch>, 1000>>();
		if (copy) {
			constexpr double kRate = 48000;
			constexpr int kBlock = 256;
			copy->prepare(kRate);
			auto wait = [&](double seconds) {
				for (double t = 0; t < seconds; t += kBlock / kRate)
					copy->idle(kBlock);
			};
			auto send = [&](std::initializer_list<uint8_t> bytes) {
				for (const auto b : bytes)
					copy->board().midiIn(b);
			};
			wait(0.3);
			copy->board().midiOut().clear();
			std::vector<uint8_t> msg;
			for (int n = 0; n < 1000 && !m_cancelScan.load(); ++n) {
				if (n % 100 == 0) {
					send({0xf0, 0x10, 0x06, 0x0a, uint8_t(n / 100), 0xf7});
					wait(0.05);
					copy->board().midiOut().clear();
				}
				send({0xf0, 0x10, 0x06, 0x04, 0x01, uint8_t(n % 100), 0xf7});
				msg.clear();
				bool got = false;
				for (double t = 0; t < 0.4 && !got; t += kBlock / kRate) {
					copy->idle(kBlock);
					for (const auto b : copy->board().midiOut()) {
						if (b == 0xf0)
							msg.clear();
						if (b < 0xf8)
							msg.push_back(b);
						if (b == 0xf7 && !msg.empty() && msg[0] == 0xf0) {
							matrix1000::presets::Patch p;
							if (matrix1000::presets::parse(msg.data(), msg.size(), p)) {
								(*result)[size_t(n)] = {true, p};
								got = true;
							}
							msg.clear();
						}
					}
					copy->board().midiOut().clear();
				}
				m_scanProgress = float(n + 1) / 1000.0f;
			}
		}
		const bool cancelled = m_cancelScan.load();
		juce::MessageManager::callAsync([this, alive = m_alive, result, cancelled] {
			if (!*alive)
				return;
			if (!cancelled) {
				for (int n = 0; n < 1000; ++n)
					if ((*result)[size_t(n)].first) {
						m_library.unitKnown[size_t(n)] = true;
						m_library.unitPatches[size_t(n)] = (*result)[size_t(n)].second;
						m_library.unitNames[size_t(n)] = matrix1000::presets::nameOf((*result)[size_t(n)].second);
					}
				m_library.saveUnit();
			}
			m_scanning = false;
			if (onPresetChanged)
				onPresetChanged();
		});
	});
}

// ---- RANDOM --------------------------------------------------------------------------------------

namespace {
int sectionOf(const matrix1000::edit::Param &p)
{
	const juce::String sec(p.section);
	if (sec == "DCO 1") return Matrix1000Processor::RDco1;
	if (sec == "DCO 2") return Matrix1000Processor::RDco2;
	if (sec == "VCF") return Matrix1000Processor::RVcf;
	if (sec.startsWith("ENV")) return Matrix1000Processor::REnv;
	if (sec.startsWith("LFO")) return Matrix1000Processor::RLfo;
	return Matrix1000Processor::RMisc;
}
} // namespace

void Matrix1000Processor::randomize(int sections, float amount, bool playable)
{
	using namespace matrix1000::edit;
	amount = juce::jlimit(0.0f, 1.0f, amount);
	auto *apvts = &m_params;
	auto get = [apvts](const juce::String &id) {
		auto *p = dynamic_cast<juce::RangedAudioParameter *>(apvts->getParameter(id));
		return p != nullptr ? juce::roundToInt(p->convertFrom0to1(p->getValue())) : 0;
	};
	std::vector<std::pair<juce::String, float>> next;
	auto roll = [&](const juce::String &id, int min, int max, bool choice) {
		const int old = get(id);
		int v = old;
		if (choice)
			v = m_random.nextFloat() < amount ? min + m_random.nextInt(max - min + 1) : old;
		else
			v = juce::roundToInt(float(old) + (float(min + m_random.nextInt(max - min + 1)) - float(old)) * amount);
		next.emplace_back(id, float(juce::jlimit(min, max, v)));
	};
	for (const auto &p : kParams) {
		if ((sectionOf(p) & sections) == 0)
			continue;
		const juce::String id(p.id);
		// Not rolled: how the unit is played (key mode, legato), not what it sounds like.
		if (id == "keymode" || id == "legato")
			continue;
		roll(id, p.min, p.max, p.choices != nullptr);
	}
	if ((sections & RMatrix) != 0)
		for (int i = 1; i <= kMatrixSlots; ++i) {
			const auto n = juce::String(i);
			roll("mod" + n + "_src", 0, 20, true);
			roll("mod" + n + "_amt", -63, 63, false);
			roll("mod" + n + "_dst", 0, 32, true);
		}

	if (playable) {
		// Keep the sound audible and usable: the amplifier open, a volume envelope that speaks and
		// ends, a filter not shut, at least one oscillator, no runaway portamento, the VCAs left alone
		// by the matrix.
		auto clamp = [&](const char *id, int lo, int hi) {
			for (auto &kv : next)
				if (kv.first == id)
					kv.second = float(juce::jlimit(lo, hi, juce::roundToInt(kv.second)));
		};
		clamp("vca1", 52, 63);
		clamp("vca2_env2", 56, 63); // audio taper: a little lower is a lot quieter
		clamp("env2_amp", 56, 63);
		clamp("env2_delay", 0, 4);
		clamp("env2_att", 0, 25);
		clamp("env2_sus", 30, 63);
		clamp("env2_rel", 0, 45);
		clamp("env2_mode", 0, 0);
		clamp("env2_lfo", 0, 0);
		for (auto &kv : next) // 4-7 wait for an external trigger, which the plugin doesn't have: silence
			if (kv.first == "env2_trig")
				kv.second = float(juce::roundToInt(kv.second) & 3);
		clamp("vcf_freq", 50, 127);
		clamp("vcf_res", 0, 50);
		clamp("porta_rate", 0, 20);
		auto value = [&](const juce::String &id) {
			for (auto &kv : next)
				if (kv.first == id)
					return juce::roundToInt(kv.second);
			return get(id);
		};
		if (value("dco1_wave") == 0 && value("dco2_wave") == 0) {
			bool found = false;
			for (auto &kv : next)
				if (kv.first == "dco1_wave") {
					kv.second = 2.0f;
					found = true;
				}
			if (!found)
				next.emplace_back("dco1_wave", 2.0f);
		}
		// The mix not wholly on an oscillator that is off (0: DCO 2 only, 63: DCO 1 only), and no
		// pulse so thin that it vanishes.
		auto put = [&](const char *id, int lo, int hi) {
			clamp(id, lo, hi);
			if (value(id) < lo || value(id) > hi)
				next.emplace_back(id, float(juce::jlimit(lo, hi, value(id))));
		};
		put("mix", value("dco2_wave") == 0 ? 42 : 0, value("dco1_wave") == 0 ? 21 : 63);
		clamp("dco1_pw", 18, 44);
		clamp("dco2_pw", 18, 44);
		clamp("dco1_pwlfo2", -20, 20);
		clamp("dco2_pwlfo2", -20, 20);
		// Velocity adds to the volume, never takes it all away; the filter isn't pulled shut.
		clamp("vca1_vel", 0, 63);
		clamp("env2_vel", 0, 63);
		clamp("vcf_env1", value("vcf_freq") < 70 ? 0 : -25, 63);
		clamp("vcf_press", 0, 63);
		int filterRoom = juce::jmax(0, value("vcf_freq") - 45) / 2; // what the buses may take together
		for (int i = 1; i <= kMatrixSlots; ++i) {
			const auto bus = "mod" + juce::String(i);
			const int dst = value(bus + "_dst"), amt = value(bus + "_amt");
			// VCA 1, VCA 2 and ENV 2's delay, attack and amplitude: off.
			if (dst == 11 || dst == 12 || dst == 18 || dst == 19 || dst == 22) {
				clamp((bus + "_dst").toRawUTF8(), 0, 0);
			} else if (dst == 9) { // VCF Freq
				const int lo = -juce::jmin(20, filterRoom);
				clamp((bus + "_amt").toRawUTF8(), lo, 63);
				filterRoom += juce::jmin(0, juce::jmax(lo, amt));
			} else if (dst == 7 || dst == 2 || dst == 5) { // Mix, pulse widths
				clamp((bus + "_amt").toRawUTF8(), -8, 8);
			}
		}
	}

	// Kept for UNDO: what was there before.
	m_beforeRandom.clear();
	for (const auto &kv : next)
		m_beforeRandom.emplace_back(kv.first, float(get(kv.first)));
	m_burst = 200;
	for (const auto &kv : next)
		if (auto *p = dynamic_cast<juce::RangedAudioParameter *>(m_params.getParameter(kv.first))) {
			p->beginChangeGesture();
			p->setValueNotifyingHost(p->convertTo0to1(kv.second));
			p->endChangeGesture();
		}
}

void Matrix1000Processor::undoRandom()
{
	m_burst = 200;
	for (const auto &kv : m_beforeRandom)
		if (auto *p = dynamic_cast<juce::RangedAudioParameter *>(m_params.getParameter(kv.first))) {
			p->beginChangeGesture();
			p->setValueNotifyingHost(p->convertTo0to1(kv.second));
			p->endChangeGesture();
		}
	m_beforeRandom.clear();
}

bool Matrix1000Processor::takeDump(const std::vector<uint8_t> &msg)
{
	// F0 10 06 01|0D <number> <268 nybbles, low first> <checksum> F7
	if (msg.size() != 275 || msg[1] != 0x10 || msg[2] != 0x06 || (msg[3] != 0x01 && msg[3] != 0x0d))
		return false;
	std::array<uint8_t, 134> b{};
	int sum = 0;
	for (size_t i = 0; i < b.size(); ++i) {
		b[i] = uint8_t((msg[5 + 2 * i] & 0x0f) | ((msg[6 + 2 * i] & 0x0f) << 4));
		sum += b[i];
	}
	if ((sum & 0x7f) != msg[273])
		return false;
	{
		const juce::SpinLock::ScopedTryLockType l(m_dumpLock);
		if (!l.isLocked())
			return m_awaitingDump.load() > 0;
		m_dump = b;
	}
	m_dumpReady = true;
	if (m_awaitingDump.load() > 0) {
		m_awaitingDump.fetch_sub(1);
		return true; // ours: kept off the plugin's MIDI out
	}
	return false;
}

void Matrix1000Processor::timerCallback()
{
	using namespace matrix1000::edit;
	if (m_dumpReady.exchange(false)) {
		std::array<uint8_t, 134> b;
		{
			const juce::SpinLock::ScopedLockType l(m_dumpLock);
			b = m_dump;
		}
		if (m_onDump) {
			auto done = std::move(m_onDump);
			m_onDump = nullptr;
			done(b);
		}
		// A dump that crossed an edit in flight would put the knob back: skip it, the next one counts.
		if (nowMs() - m_lastEditMs.load() > 600) {
			const juce::ScopedValueSetter<bool> s(m_syncing, true);
			auto set = [this](const juce::String &id, int v) {
				if (auto *p = dynamic_cast<juce::RangedAudioParameter *>(m_params.getParameter(id))) {
					const float n = p->convertTo0to1(float(v));
					if (std::abs(p->getValue() - n) > 1.0e-6f)
						p->setValueNotifyingHost(n);
				}
			};
			for (const auto &p : kParams)
				set(p.id, juce::jlimit(p.min, p.max, fromByte(b[size_t(p.byte)], p.min)));
			for (int i = 0; i < kMatrixSlots; ++i) {
				const auto n = juce::String(i + 1);
				set("mod" + n + "_src", juce::jlimit(0, 20, int(b[size_t(kMatrixByte + 3 * i)])));
				set("mod" + n + "_amt", fromByte(b[size_t(kMatrixByte + 3 * i + 1)], -63));
				set("mod" + n + "_dst", juce::jlimit(0, 32, int(b[size_t(kMatrixByte + 3 * i + 2)])));
			}
			m_patchKnown = true;
		}
	}
	// Read the patch only when it may have changed: a program change, the panel's keys, a new session.
	// Never on a timer: a dump is 275 bytes on MIDI OUT, and the firmware busy with it would hold notes.
	if (!m_romOk || !m_powered.load() || m_warming.load())
		return;
	if (m_programChanged.exchange(false)) {
		m_patchKnown = false;
		m_awaitingDump = 0;
		m_readAt = nowMs() + 250; // once the unit has settled on the new patch
	}
	if (m_readAt != 0 && nowMs() >= m_readAt) {
		m_readAt = 0;
		readPatch();
	}
}

Matrix1000Processor::Matrix1000Processor(const juce::MemoryBlock *os, const juce::MemoryBlock *patches, lemus::Artwork artwork,
                                         const juce::MemoryBlock *banks)
	: AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
	  m_params(*this, nullptr, "MATRIX1000", layout()), m_artwork(std::move(artwork))
{
	m_volume = m_params.getRawParameterValue("volume");
	for (const auto &p : matrix1000::edit::kParams)
		m_params.addParameterListener(p.id, this);
	for (int i = 1; i <= matrix1000::edit::kMatrixSlots; ++i)
		for (const char *k : {"_src", "_amt", "_dst"})
			m_params.addParameterListener("mod" + juce::String(i) + k, this);
	for (auto &e : m_pendingEdit)
		e = kNoEdit;
	for (auto &e : m_pendingSlot)
		e = false;
	m_programChanged = true; // read the patch once the unit is up
	startTimer(100);
	m_queue.reserve(64);
	m_midiOutBytes.reserve(512);
	m_romOk = os != nullptr && os->getSize() == 0x8000 && patches != nullptr && patches->getSize() == 0x10000;
	if (!m_romOk)
		return;
	m_os.assign(static_cast<const uint8_t *>(os->getData()), static_cast<const uint8_t *>(os->getData()) + 0x8000);
	m_patches.assign(static_cast<const uint8_t *>(patches->getData()), static_cast<const uint8_t *>(patches->getData()) + 0x10000);
	if (banks != nullptr)
		m_banks.assign(static_cast<const uint8_t *>(banks->getData()), static_cast<const uint8_t *>(banks->getData()) + banks->getSize());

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

Matrix1000Processor::~Matrix1000Processor()
{
	stopTimer();
	*m_alive = false;
	m_cancelScan = true;
	if (m_scanThread.joinable())
		m_scanThread.join();
	m_cancelWarm = true;
	if (m_warmThread.joinable())
		m_warmThread.join();
}

juce::File Matrix1000Processor::warmCacheFile() const
{
	return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
	    .getChildFile("Application Support")
#endif
	    .getChildFile("Lemus")
	    .getChildFile("matrix1000")
	    .getChildFile(m_banks.empty() ? matrix1000::kFactoryFile : matrix1000::kFactoryPatchesFile);
}

std::unique_ptr<matrix1000::Machine> Matrix1000Processor::newMachine(const std::vector<uint8_t> *ram, uint32_t held, bool live) const
{
	auto m = std::make_unique<matrix1000::Machine>(m_os.data(), m_patches.data());
	m->fixFirmware();
	m->prepare(m_rate);
	if (ram != nullptr && ram->size() == size_t(kRamSize))
		std::copy(ram->begin(), ram->end(), m->board().ram().begin());
	if (held == 0 && !live) {
		matrix1000::boot(*m);
		return m;
	}
	for (int k = 0; k < matrix1000::Board::kKeys; ++k)
		if ((held >> k) & 1)
			m->board().setKey(k, true);
	m->powerOn();
	return m;
}

void Matrix1000Processor::startWarmUp()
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
			matrix1000::Machine m(m_os.data(), m_patches.data());
			m.fixFirmware();
			const auto result = matrix1000::warmUp(m, [this] { return m_cancelWarm.load(); }, m_banks);
			if (m_cancelWarm)
				return;
			ram.assign(m.board().ram().begin(), m.board().ram().end());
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

void Matrix1000Processor::waitForWarmUp()
{
	if (m_warmThread.joinable())
		m_warmThread.join();
}

bool Matrix1000Processor::isBusesLayoutSupported(const BusesLayout &layouts) const
{
	const auto out = layouts.getMainOutputChannelSet();
	return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono()) && layouts.inputBuses.isEmpty();
}

void Matrix1000Processor::prepareToPlay(double sampleRate, int)
{
	m_rate = sampleRate;
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	if (m_machine)
		m_machine->prepare(sampleRate);
	setLatencySamples(m_machine ? juce::roundToInt(m_machine->latencySamples()) : 0);
}

void Matrix1000Processor::setKey(int key, bool down)
{
	if (key >= 0 && key < matrix1000::Board::kKeys) {
		if (down)
			m_keysDown.fetch_or(1u << key);
		else
			m_keysDown.fetch_and(~(1u << key));
	}
	if (!down)
		m_programChanged = true; // the panel may have changed the patch: the knobs read it again
	const juce::SpinLock::ScopedLockType l(m_queueLock);
	m_queue.push_back({key, down});
}

void Matrix1000Processor::setPowered(bool on)
{
	if (on == m_powered.load())
		return;
	if (on && m_romOk) {
		// The firmware starts again from the battery RAM (built here, swapped in by the audio thread),
		// live, as on the unit: OS 1.11 shows its version (111) for about 0.35 s, silent, then the
		// patch. Keys held through the power-on are down from the reset; panel input queued while the
		// unit was off is dropped, as a unit that is off takes none, and the held keys stand for it.
		{
			const juce::SpinLock::ScopedLockType l(m_queueLock);
			m_queue.clear();
		}
		const auto r = ram();
		auto next = newMachine(&r, m_keysDown.load(), true);
		std::unique_ptr<matrix1000::Machine> old;
		const juce::SpinLock::ScopedLockType l(m_swapLock);
		old = std::move(m_retired); // freed here, off the audio thread, after the lock
		m_pending = std::move(next);
	}
	m_powered = on;
}

void Matrix1000Processor::collectMidiOut(matrix1000::Machine &m, juce::MidiBuffer &out, int sample)
{
	auto &bytes = m.board().midiOut();
	for (const auto b : bytes) {
		if (b >= 0xf8) {
			out.addEvent(&b, 1, sample); // real-time bytes stand alone
			continue;
		}
		const bool inSysEx = !m_midiOutBytes.empty() && m_midiOutBytes[0] == 0xf0;
		if (b == 0xf7 && !inSysEx) {
			m_midiOutBytes.clear(); // the firmware sends a lone F7 ahead of its identity reply: no message of its own
			continue;
		}
		if (b >= 0x80 && !(inSysEx && b == 0xf7))
			m_midiOutBytes.clear();
		m_midiOutBytes.push_back(b);
		const uint8_t status = m_midiOutBytes[0];
		if (status < 0x80) {
			m_midiOutBytes.clear(); // data with no status: dropped
			continue;
		}
		if (status == 0xf0) {
			if (b == 0xf7) {
				if (!takeDump(m_midiOutBytes))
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

void Matrix1000Processor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midi)
{
	juce::ScopedNoDenormals noDenormals;
	const int n = buffer.getNumSamples();
	// An offline render waits for a first start's calibration rather than starting silent.
	if (isNonRealtime())
		while (m_warming.load())
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
	{
		// The machine it replaces is kept for the message thread to free: nothing is freed here. A
		// swap waits while the last one's is still kept.
		const juce::SpinLock::ScopedTryLockType l(m_swapLock);
		if (l.isLocked() && m_pending && !m_retired) {
			m_retired = std::move(m_machine);
			m_machine = std::move(m_pending);
			m_machine->prepare(m_rate);
		}
	}
	if (!m_romOk || !m_machine || !m_powered.load()) {
		buffer.clear();
		midi.clear();
		if (!m_powered.load()) {
			const juce::SpinLock::ScopedTryLockType l(m_displayLock);
			if (l.isLocked())
				m_display = {};
		}
		return;
	}
	auto &m = *m_machine;
	m.setVolume(double(m_volume->load()) / 10.0);
	{
		const juce::SpinLock::ScopedLockType l(m_queueLock);
		for (const auto &e : m_queue)
			m.board().setKey(e.key, e.down);
		m_queue.clear();
	}

	float *left = buffer.getWritePointer(0);
	juce::MidiBuffer out;
	int pos = 0;
	auto run = [&](int to) {
		if (to <= pos)
			return;
		m.process(left + pos, to - pos);
		pos = to;
	};
	for (const auto meta : midi) {
		run(juce::jlimit(0, n, meta.samplePosition));
		const auto msg = meta.getMessage();
		if (msg.isProgramChange())
			m_programChanged = true;
		// System exclusive not Oberheim's stays out of the firmware: Logic and GarageBand send an
		// instrument a master fine tuning and a MIDI tuning dump (about 420 bytes) at each Play, and at
		// MIDI's 0.32 ms a byte through the ACIA it would hold the first notes back about 130 ms (the
		// 909's forum t/67). The firmware ignores them. The universal Device Inquiry does go in: OS 1.11
		// answers it, and editors look for the unit with it.
		if (msg.isSysEx() && !firmwareTakes(msg.getSysExData(), msg.getSysExDataSize()))
			continue;
		const auto *d = msg.getRawData();
		for (int i = 0; i < msg.getRawDataSize(); ++i)
			m.board().midiIn(d[i]);
	}
	run(n);
	// UNIT 1000: knob edits after the host's MIDI, one at a time (sendPendingEdit).
	m_editGap = juce::jmax(0, m_editGap - n);
	m_scriptWait = juce::jmax(0, m_scriptWait - n);
	bool scripted = false;
	{
		const juce::SpinLock::ScopedTryLockType l(m_queueLock);
		if (l.isLocked() && !m_script.empty()) {
			scripted = true;
			if (m_scriptWait == 0 && m.board().midiInPending() == 0) {
				if (m_script.front().key >= 0)
					m.board().setKey(m_script.front().key, m_script.front().down);
				for (const auto b : m_script.front().bytes)
					m.board().midiIn(b);
				m_scriptWait = int(m_script.front().gap * m_rate);
				m_script.pop_front();
			}
		}
	}
	if (!scripted && m_scriptWait == 0)
		sendPendingEdit(m);
	for (int c = 1; c < buffer.getNumChannels(); ++c)
		buffer.copyFrom(c, 0, buffer, 0, 0, n); // the unit's one output on both sides
	m_asleep.store(m.asleep(), std::memory_order_relaxed);
	collectMidiOut(m, out, juce::jmax(0, n - 1));
	midi.swapWith(out);

	const juce::SpinLock::ScopedTryLockType l(m_displayLock);
	if (l.isLocked()) {
		m_display.digits = m.board().digits();
		m_display.leds = m.board().leds();
		m_solvers = m.solverStats();
	}
}

matrix1000::Solvers Matrix1000Processor::solverStats() const
{
	const juce::SpinLock::ScopedLockType l(m_displayLock);
	return m_solvers;
}

Matrix1000Processor::Display Matrix1000Processor::display() const
{
	const juce::SpinLock::ScopedLockType l(m_displayLock);
	return m_display;
}

juce::String Matrix1000Processor::status() const
{
	if (!m_romOk)
		return "ROMs missing";
	if (m_warming)
		return "CALIBRATING: first start, the unit re-initializes and calibrates itself";
	return {};
}

std::vector<uint8_t> Matrix1000Processor::ram() const
{
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	if (m_pending)
		return {m_pending->board().ram().begin(), m_pending->board().ram().end()};
	if (!m_machine)
		return {};
	return {m_machine->board().ram().begin(), m_machine->board().ram().end()};
}

void Matrix1000Processor::setRam(const std::vector<uint8_t> &ram)
{
	if (!m_romOk)
		return;
	m_cancelWarm = true;
	if (m_warmThread.joinable())
		m_warmThread.join();
	m_warming = false;
	auto next = newMachine(&ram);
	std::unique_ptr<matrix1000::Machine> old;
	const juce::SpinLock::ScopedLockType l(m_swapLock);
	old = std::move(m_retired);
	m_pending = std::move(next);
}

void Matrix1000Processor::getStateInformation(juce::MemoryBlock &destData)
{
	auto state = m_params.copyState();
	state.setProperty("model", m_modelVersion, nullptr);
	state.setProperty("power", m_powered.load(), nullptr);
	const auto r = ram();
	if (!r.empty())
		state.setProperty("ram", juce::MemoryBlock(r.data(), r.size()).toBase64Encoding(), nullptr);
	if (auto xml = state.createXml())
		copyXmlToBinary(*xml, destData);
}

void Matrix1000Processor::setStateInformation(const void *data, int sizeInBytes)
{
	auto xml = getXmlFromBinary(data, sizeInBytes);
	if (xml == nullptr || !xml->hasTagName(m_params.state.getType()))
		return;
	auto state = juce::ValueTree::fromXml(*xml);
	m_modelVersion = int(state.getProperty("model", kModelVersion));
	m_powered = bool(state.getProperty("power", true));
	juce::MemoryBlock block;
	std::vector<uint8_t> r;
	if (block.fromBase64Encoding(state.getProperty("ram").toString()) && block.getSize() == size_t(kRamSize)) {
		const auto *p = static_cast<const uint8_t *>(block.getData());
		r.assign(p, p + kRamSize);
	}
	state.removeProperty("model", nullptr);
	state.removeProperty("power", nullptr);
	state.removeProperty("ram", nullptr);
	m_params.replaceState(state);
	if (!r.empty())
		setRam(r);
}

juce::AudioProcessorEditor *Matrix1000Processor::createEditor() { return new Matrix1000Editor(*this); }
