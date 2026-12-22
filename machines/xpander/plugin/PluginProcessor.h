// The Xpander as a plugin: the machine (core/machine.h) with its real firmware; host MIDI into
// MIDI IN as a serial stream, MIDI OUT back to the host; the panel's buttons, encoders and VOLUME;
// the six VOICE outs as extra mono outputs. The battery RAM (patches, multis, the master page and
// the tuning corrections) is the session's state.
//
// A new instance is a unit as it leaves the factory: memory reset and tuned. The first time the
// machine starts on a computer it runs its own RESET MEMORY and TUNE ALL (core/warm.h) in the
// background, which takes a while, and keeps the result in Lemus's folder; every new instance
// after that starts from it.
#pragma once

#include "xpander/core/machine.h"

#include "host/Artwork.h"
#include "Firmware.h"
#include "Presets.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

class XpanderProcessor : public juce::AudioProcessor, public lemus::ArtworkUser,
                         private juce::AudioProcessorValueTreeState::Listener, private juce::Timer {
public:
	// main: the four main-board EPROMs in order (U8, U7, U6, U5); voice: U912, U914. patches:
	// Oberheim's factory single patches as SysEx dumps (FACTORY1.SYX), or null: a new unit then has
	// them in its memory.
	XpanderProcessor(const std::vector<const juce::MemoryBlock *> &main, const std::vector<const juce::MemoryBlock *> &voice,
	                 lemus::Artwork artwork = {}, const juce::MemoryBlock *patches = nullptr);
	~XpanderProcessor() override;

	void prepareToPlay(double sampleRate, int samplesPerBlock) override;
	void releaseResources() override {}
	bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
	void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

	juce::AudioProcessorEditor *createEditor() override;
	bool hasEditor() const override { return true; }

	const juce::String getName() const override { return "Xpander"; }
	bool acceptsMidi() const override { return true; }
	bool producesMidi() const override { return true; }
	bool isMidiEffect() const override { return false; }
	// A release can run for many seconds (the envelopes' longest times).
	double getTailLengthSeconds() const override { return 30.0; }

	int getNumPrograms() override { return 1; }
	int getCurrentProgram() override { return 0; }
	void setCurrentProgram(int) override {}
	const juce::String getProgramName(int) override { return "Default"; }
	void changeProgramName(int, const juce::String &) override {}

	void getStateInformation(juce::MemoryBlock &destData) override;
	void setStateInformation(const void *data, int sizeInBytes) override;

	void setArtwork(lemus::Artwork artwork) override { m_artwork = std::move(artwork); }
	const lemus::Artwork &artwork() const { return m_artwork; }

	// Model 2 raised the output to Lemus's level standard (RULES.md): 23 dB over model 1's, on every
	// output. A session saved with model 1 keeps its level.
	static constexpr int kModelVersion = 2;
	static constexpr double kLevelDb = 23.0;
	int modelVersion() const { return m_modelVersion.load(); }
	float outputGain() const { return modelVersion() < 2 ? 1.0f : juce::Decibels::decibelsToGain(float(kLevelDb)); }
	juce::AudioProcessorValueTreeState &params() { return m_params; }
	bool romsLoaded() const { return m_romOk; }

	// UNIT XP. Every sound parameter is a host parameter; an edit goes into the firmware as its own
	// SysEx (EditParams.h), and the knobs follow the unit's edit buffer.
	juce::String patchName() const { return m_patchName; } // message thread; "" until read
	bool patchKnown() const { return m_patchName.isNotEmpty(); }
	bool multiMode() const { return m_multi.load(); } // the editor waits: it edits single patches
	const xpander::edit::Patch &patch() const { return m_shown; }

	// PRESETS (message thread). The user's library, and the unit's 100 single patches as they are now.
	xpander::presets::Library &library() { return m_library; }
	const std::array<xpander::edit::Patch, xpander::fw::kPrograms> &unitPatches() const { return m_unitPatches; }
	// Reads those that changed since, for about `ms` at most; true if there may be more.
	bool readUnitPatches(int ms);
	bool unitPatchRead(int program) const { return m_unitRead[size_t(program)]; }
	// A patch into the unit's edit buffer. The unit has no message for that: it is put in the current
	// program's place, the program selected again (about 10 ms), and the place given back.
	void loadPatch(const xpander::edit::Patch &p);
	void selectUnitPatch(int program);
	void storePatch(int program, const xpander::edit::Patch &p); // and selects it
	void fetchPatch(const std::function<void(const xpander::edit::Patch &)> &done) { done(m_shown); }
	int currentPreset = -1, currentUnitPatch = -1;
	juce::String currentName;             // the preset last loaded, for the page's messages
	std::function<void()> onPresetChanged; // the editor's

	// RANDOM. sections: bits of RandomSection; amount 0-1 (0: nothing changes, 1: a new patch);
	// playable: keep the sound audible and usable. undoRandom() brings back the sound before the last roll.
	enum RandomSection { RVco1 = 1, RVco2 = 2, RVcf = 4, RFmLag = 8, REnv = 16, RLfo = 32, RRamp = 64, RMatrix = 128 };
	void randomize(int sections, float amount, bool playable);
	bool canUndoRandom() const { return m_canUndo; }
	void undoRandom();
	int randomSections = RVco1 | RVco2 | RVcf | REnv | RLfo | RMatrix;
	float randomAmount = 0.5f;
	bool randomPlayable = true;

	bool rowRefused(int row) const { return (m_refused.load() >> row) & 1; } // six sources per destination
	// MIDI control: a controller number per parameter, learnt from the next one that moves. A mapped
	// controller moves its parameter and doesn't reach the unit.
	void learn(const juce::String &paramId) { m_learnId = paramId, m_learned = -1, m_learning = paramId.isNotEmpty(); }
	const juce::String &learning() const { return m_learnId; }
	int ccOf(const juce::String &paramId) const;
	void setCc(const juce::String &paramId, int cc); // -1: none

	// Panel -> machine, queued for the audio thread.
	void setSwitch(int column, int row, bool down);
	void turnEncoder(int encoder, int steps);
	void setMemoryProtect(bool on);
	bool memoryProtect() const { return m_protect.load(); }
	// POWER (rear): off stops the unit (silence, dark panel); on starts the firmware again from the
	// battery RAM, as at power-on, in real time. Saved with the session.
	bool powered() const { return m_powered.load(); }
	void setPowered(bool on);

	// Machine -> panel, copied at the end of each block.
	struct Display {
		xpander::MainBoard::Segments vfd{};
		uint8_t led1 = 0xff, led2 = 0xff; // active low
		std::array<uint8_t, 8> switches{}; // held, by column (bit per row)
	};
	Display display() const;
	// What the bar says: "" when ready, else e.g. "TUNING (first start)".
	juce::String status() const;
	std::string displayText(int d) const;

	// Tests and tools.
	std::vector<uint8_t> ram() const;
	void setRam(const std::vector<uint8_t> &ram); // and power on, as after a session load
	bool warmingUp() const { return m_warming.load(); }
	bool asleep() const { return m_asleep.load(std::memory_order_relaxed); }
	void waitForWarmUp();
	juce::File warmCacheFile() const; // the factory state, with or without the patches
	bool factoryPatches() const { return !m_patches.empty(); }
	// The voices' solvers since the machine was last prepared, as the last block left them
	// (core/solver_stats.h; tools/corners).
	xpander::Solvers solverStats() const;

private:
	static juce::AudioProcessorValueTreeState::ParameterLayout layout();
	void parameterChanged(const juce::String &id, float value) override;
	void timerCallback() override;
	// audio thread, between blocks of samples: the edits, a patch being loaded, the look at the patch
	void service(xpander::Machine &m, int samples);
	bool serviceLoad(xpander::Machine &m); // true while a load is going on
	void sendEdit(xpander::Machine &m);
	bool busy() const { return m_loadStep != 0 || m_jobWaiting.load() || m_selectSent || m_confirm > 0 || m_edits.load() > 0; }
	xpander::fw::Image packed(const xpander::edit::Patch &p);
	xpander::Machine &packer();
	bool takeController(const juce::MidiMessage &);
	void loadCcMap(const juce::String &);
	juce::String saveCcMap() const;
	// A unit with this battery RAM. Warm (a plugin load, a session: not a power-on): the firmware's
	// start (core/warm.h boot, about 3 s) run ahead here. Live (POWER): only reset; the audio thread
	// runs the start in real time, as the unit does.
	std::unique_ptr<xpander::Machine> newMachine(const std::vector<uint8_t> *ram, bool live = false) const;
	void startWarmUp();
	void feedMidi(xpander::Machine &m, const juce::MidiMessage &msg);
	void collectMidiOut(xpander::Machine &m, juce::MidiBuffer &out, int sample);

	struct PanelEvent {
		enum Kind : uint8_t { Switch, Encoder } kind;
		int a, b;
		bool down;
	};

	juce::AudioProcessorValueTreeState m_params;
	std::atomic<float> *m_volume = nullptr;
	lemus::Artwork m_artwork;
	std::vector<uint8_t> m_mainRom, m_voiceRom, m_patches;
	bool m_romOk = false;
	std::atomic<int> m_modelVersion{kModelVersion};
	double m_rate = 48000;

	std::unique_ptr<xpander::Machine> m_machine;
	std::unique_ptr<xpander::Machine> m_pending; // a machine built off the audio thread, swapped in
	juce::SpinLock m_swapLock;
	std::thread m_warmThread;
	std::atomic<bool> m_warming{false}, m_cancelWarm{false}, m_protect{false}, m_powered{true}, m_asleep{false};

	juce::SpinLock m_queueLock;
	std::vector<PanelEvent> m_queue;
	std::array<uint8_t, 8> m_held{};
	std::vector<uint8_t> m_midiOutBytes;
	std::vector<float> m_scratch;

	mutable juce::SpinLock m_displayLock;
	Display m_display;
	xpander::Solvers m_solvers;

	// UNIT XP
	static constexpr int kNoEdit = -1000;
	std::vector<std::atomic<int>> m_pendingEdit; // the latest value only, per parameter
	std::atomic<uint32_t> m_pendingRows{0};      // matrix rows edited
	struct RowParams {
		std::atomic<float> *source, *amount, *quantize, *dest;
	};
	std::array<RowParams, xpander::edit::kRows> m_rowParams{};
	std::atomic<uint32_t> m_refused{0};
	std::atomic<juce::uint32> m_lastEditMs{0};
	std::atomic<int> m_edits{0}; // whether any wait (a hint: finer steps while they do)
	std::atomic<bool> m_multi{false};
	// audio thread
	xpander::edit::Matrix m_matrix;
	xpander::edit::Rows m_wantRows;
	xpander::edit::Message m_out{}; // the edit on its way: sent once its page is open
	bool m_selectSent = false, m_rowsDirty = false;
	int m_nextEdit = 0, m_confirm = 0, m_confirmParam = -1, m_confirmValue = 0, m_wait = 0, m_settle = 0, m_snapGap = 0;
	// a patch to load, or a program to select or store: message thread to audio thread
	struct Job {
		int program = -1; // -1: the current one, its place borrowed
		bool hasImage = false, store = false;
		xpander::fw::Image image{};
		xpander::edit::Patch target{};
	};
	juce::SpinLock m_jobLock;
	Job m_job;
	std::atomic<bool> m_jobWaiting{false};
	Job m_load;
	int m_loadStep = 0, m_loadProgram = 0, m_loadWait = 0;
	bool m_tookPrograms = true;
	xpander::fw::Image m_borrowed{}; // what the place held
	std::atomic<int> m_borrowedProgram{-1};
	// the unit's edit buffer, copied by the audio thread for the message thread
	juce::SpinLock m_snapLock;
	xpander::edit::Patch m_snap{};
	xpander::edit::Rows m_snapRows;
	xpander::edit::Pans m_snapPans{};
	bool m_snapNew = false;
	// message thread
	xpander::edit::Patch m_shown{}, m_beforeRandom{};
	bool m_canUndo = false;
	juce::Random m_random;
	xpander::presets::Library m_library;
	std::array<xpander::edit::Patch, xpander::fw::kPrograms> m_unitPatches{};
	std::array<xpander::fw::Image, xpander::fw::kPrograms> m_unitImages{};
	std::array<bool, xpander::fw::kPrograms> m_unitRead{};
	bool readUnitPatch(const xpander::fw::Ram &, int program);
	std::unique_ptr<xpander::Machine> m_packer; // a second unit, never heard: the firmware packs patches on it
	juce::String m_patchName, m_learnId;
	bool m_syncing = false;
	std::array<juce::String, 128> m_ccId;
	std::array<std::atomic<bool>, 128> m_ccMapped{};
	std::array<std::atomic<int>, 128> m_ccValue{};
	std::atomic<bool> m_learning{false};
	std::atomic<int> m_learned{-1};

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XpanderProcessor)
};
