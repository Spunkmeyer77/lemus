// The Matrix-1000 as a plugin: the machine (core/machine.h) with its real firmware; host MIDI into
// MIDI IN as a serial stream, MIDI OUT back to the host; the panel's 15 keys, VOLUME and POWER. The
// battery RAM (patches 000-199, the settings, the calibration) is the session's state: a session
// reopens the unit as it was (its patch, its mode), not from a power-on.
//
// A new instance is a unit as it leaves the factory: re-initialized and calibrated. The first time
// the machine starts on a computer it runs its own calibration (core/warm.h) in the background, which
// takes a while, and keeps the result in Lemus's folder; every new instance after that starts from it.
#pragma once

#include "matrix1000/core/machine.h"

#include "host/Artwork.h"
#include "EditParams.h"
#include "Presets.h"

#include <deque>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

class Matrix1000Processor : public juce::AudioProcessor, public lemus::ArtworkUser,
                            private juce::AudioProcessorValueTreeState::Listener, private juce::Timer {
public:
	// os: OS v1.11 (U804, 32 KB); patches: the patch ROM (U803, 64 KB); banks: the factory patches
	// 000-199 as a SysEx file of single patches, or null: a new unit then has them in its memory
	// (received through MIDI IN at the first start), else banks 0-1 start blank.
	Matrix1000Processor(const juce::MemoryBlock *os, const juce::MemoryBlock *patches, lemus::Artwork artwork = {},
	                    const juce::MemoryBlock *banks = nullptr);
	~Matrix1000Processor() override;

	void prepareToPlay(double sampleRate, int samplesPerBlock) override;
	void releaseResources() override {}
	bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
	void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;

	juce::AudioProcessorEditor *createEditor() override;
	bool hasEditor() const override { return true; }

	const juce::String getName() const override { return "Matrix-1000"; }
	bool acceptsMidi() const override { return true; }
	bool producesMidi() const override { return true; }
	bool isMidiEffect() const override { return false; }
	// The envelopes' longest release (a little over 30 s at 63) [manual: no figure; from the firmware's
	// table, to measure].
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

	static constexpr int kModelVersion = 1;
	int modelVersion() const { return m_modelVersion; }
	juce::AudioProcessorValueTreeState &params() { return m_params; }

	// UNIT 1000: read the patch in the edit buffer back into the knobs now (also done on its own
	// after a patch change and every so often while nothing is being edited).
	void readPatch();

	// PRESETS (message thread). The library: the user's presets and what the unit holds.
	matrix1000::presets::Library &library() { return m_library; }
	// A patch into the unit's edit buffer (as an editor sends it); the knobs follow.
	void loadPatch(const matrix1000::presets::Patch &p);
	// Patch 000-999 selected on the unit itself, its three digits typed on the panel's keys as a
	// player does (whatever the unit's MIDI settings). The display shows the number; the knobs follow.
	void selectUnitPatch(int number);
	// A patch into memory slot 000-199, as a librarian stores it (Set Bank, the patch, bank unlocked).
	void storePatch(int slot, const matrix1000::presets::Patch &p);
	// The patch in the edit buffer, read fresh from the unit, to `done` on the message thread.
	void fetchPatch(std::function<void(const matrix1000::presets::Patch &)> done);
	// Reads all 1000 patches from a copy of the unit, off the audio (the sound isn't touched).
	void scanUnit();
	bool scanning() const { return m_scanning.load(); }
	float scanProgress() const { return m_scanProgress.load(); }
	// The library entry last loaded or saved (-1: none) and the unit patch (-1: none), for the header.
	int currentPreset = -1, currentUnitPatch = -1;
	juce::String currentName;
	std::function<void()> onPresetChanged; // the editor's: the header's name

	// The RANDOM page. sections: bits of RandomSection; amount 0-1 (0: nothing changes, 1: a new
	// patch); playable: keep the sound audible and usable. The knobs move (the host sees it), and the
	// new values go to the unit as one burst. undoRandom() goes back to the sound before the last roll.
	enum RandomSection { RDco1 = 1, RDco2 = 2, RVcf = 4, REnv = 8, RLfo = 16, RMatrix = 32, RMisc = 64 };
	void randomize(int sections, float amount, bool playable);
	bool canUndoRandom() const { return !m_beforeRandom.empty(); }
	void undoRandom();
	// The RANDOM page's settings, kept while the plugin is loaded.
	int randomSections = RDco1 | RDco2 | RVcf | REnv | RLfo | RMatrix;
	float randomAmount = 0.5f;
	bool randomPlayable = true;
	// Whether the knobs show the firmware's edit buffer (a dump has arrived since the last patch change).
	bool patchKnown() const { return m_patchKnown.load(); }
	bool romsLoaded() const { return m_romOk; }

	// Panel -> machine, queued for the audio thread (matrix1000::Board::Key order).
	void setKey(int key, bool down);
	// POWER (the front rocker): off stops the unit (silence, dark panel); on starts the firmware
	// again from the battery RAM, as at power-on. Saved with the session.
	bool powered() const { return m_powered.load(); }
	void setPowered(bool on);

	// Machine -> panel, copied at the end of each block.
	struct Display {
		std::array<uint8_t, 3> digits{}; // segments a-g, dp (1 = lit)
		uint8_t leds = 0;                // Patch, Channel, Fine Tune, Units, Data Dump, Ext. Funct.
	};
	Display display() const;
	// What the bar says: "" when ready, else e.g. "CALIBRATING (first start)".
	juce::String status() const;

	// Tests and tools.
	std::vector<uint8_t> ram() const;
	void setRam(const std::vector<uint8_t> &ram); // as after a session load
	bool warmingUp() const { return m_warming.load(); }
	bool asleep() const { return m_asleep.load(std::memory_order_relaxed); }
	void waitForWarmUp();
	juce::File warmCacheFile() const; // the factory state, with or without banks 0-1
	bool factoryBanks() const { return !m_banks.empty(); }
	matrix1000::Solvers solverStats() const;

private:
	static juce::AudioProcessorValueTreeState::ParameterLayout layout();
	void parameterChanged(const juce::String &id, float value) override;
	void timerCallback() override;

	bool takeDump(const std::vector<uint8_t> &msg); // true: an edit-buffer dump we asked for
	// held: the panel keys down (bit per matrix1000::Board::Key). With none, the firmware is run past
	// its power-on (the version shown, then the patch) before the machine is handed over; with keys
	// held they are down from the reset and the power-on runs live, as the firmware's power-up
	// combinations need (Enter: re-initialization, owner's manual p. 39).
	// A unit with this battery RAM: started ahead (a plugin load or a session: not a power-on), or
	// live (POWER, or keys held through it): the firmware's start runs as the audio plays.
	std::unique_ptr<matrix1000::Machine> newMachine(const std::vector<uint8_t> *ram, uint32_t held = 0, bool live = false) const;
	void startWarmUp();
	void collectMidiOut(matrix1000::Machine &m, juce::MidiBuffer &out, int sample);

	struct KeyEvent {
		int key;
		bool down;
	};

	juce::AudioProcessorValueTreeState m_params;
	std::atomic<float> *m_volume = nullptr;
	lemus::Artwork m_artwork;
	std::vector<uint8_t> m_os, m_patches, m_banks;
	bool m_romOk = false;
	int m_modelVersion = kModelVersion;
	double m_rate = 48000;

	std::unique_ptr<matrix1000::Machine> m_machine;
	std::unique_ptr<matrix1000::Machine> m_pending; // a machine built off the audio thread, swapped in
	std::unique_ptr<matrix1000::Machine> m_retired; // the one a swap replaced, freed off the audio thread
	juce::SpinLock m_swapLock;
	std::thread m_warmThread;
	std::atomic<bool> m_warming{false}, m_cancelWarm{false}, m_powered{true}, m_asleep{false};

	juce::SpinLock m_queueLock;
	std::vector<KeyEvent> m_queue;
	std::atomic<uint32_t> m_keysDown{0}; // the panel keys held, kept while the unit is off
	std::vector<uint8_t> m_midiOutBytes;

	// UNIT 1000
	// Edits waiting for the firmware: the latest value only, per parameter (kNoEdit: none). The
	// audio thread sends one at a time, and only while the unit's MIDI IN is idle, so a knob sweep
	// never builds a backlog in front of the notes.
	static constexpr int kNoEdit = -1000;
	std::array<std::atomic<int>, matrix1000::edit::kNumParams> m_pendingEdit;
	std::array<std::atomic<bool>, matrix1000::edit::kMatrixSlots> m_pendingSlot;
	std::atomic<bool> m_pendingRead{false};
	int m_nextEdit = 0;                         // audio thread: round-robin position
	int m_editGap = 0;                          // audio thread: samples an edit waits at most for the firmware
	void sendPendingEdit(matrix1000::Machine &m);
	bool sendOneEdit(matrix1000::Machine &m, bool request); // true: something went out
	std::atomic<int> m_burst{0};
	// Timed messages for the unit (patch loads and stores): each waits `gap` seconds after the last.
	struct Timed {
		std::vector<uint8_t> bytes;
		double gap;
		int key = -1; // a panel key instead of bytes (0-9 the digits)
		bool down = false;
	};
	std::deque<Timed> m_script; // under m_queueLock
	int m_scriptWait = 0;       // audio thread
	void queueTimed(std::vector<uint8_t> bytes, double gap);
	matrix1000::presets::Library m_library;
	std::function<void(const matrix1000::presets::Patch &)> m_onDump;
	std::thread m_scanThread;
	std::atomic<bool> m_scanning{false}, m_cancelScan{false};
	std::atomic<float> m_scanProgress{0.0f};
	std::shared_ptr<std::atomic<bool>> m_alive = std::make_shared<std::atomic<bool>>(true);                // blocks left in which edits go out back to back (RANDOM)
	std::vector<std::pair<juce::String, float>> m_beforeRandom; // message thread: values before the last roll
	juce::Random m_random;
	juce::SpinLock m_dumpLock;
	std::array<uint8_t, 134> m_dump{};         // the last edit-buffer dump, under m_dumpLock
	std::atomic<bool> m_dumpReady{false}, m_patchKnown{false};
	std::atomic<int> m_awaitingDump{0};        // requests in flight
	std::atomic<juce::uint32> m_lastEditMs{0};
	std::atomic<bool> m_programChanged{false};
	juce::uint32 m_readAt = 0;                 // message thread: when to read the patch
	bool m_syncing = false;                    // message thread: knobs set from a dump, nothing sent

	mutable juce::SpinLock m_displayLock;
	Display m_display;
	matrix1000::Solvers m_solvers;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Matrix1000Processor)
};
