// UNIT 1000 (Transistor Labs fork): every sound parameter of a Matrix-1000 single patch, as host
// parameters. Each edit goes into the firmware as the unit's own Remote Parameter Edit SysEx
// (F0 10 06 06 <param> <value> F7; the modulation matrix: F0 10 06 0B <bus> <src> <amount> <dest> F7),
// and the knobs read the patch back from the firmware's edit-buffer dump (patch layout: owner's
// manual pp. 45-50, as tools/common/patch.h). Signed values travel as 7-bit two's complement.
#pragma once

#include <array>
#include <cstdint>

namespace matrix1000::edit {

struct Param {
	const char *id;      // host parameter ID
	const char *name;    // host / panel name
	const char *section; // panel group
	int number;          // Matrix-6/1000 parameter number (Remote Parameter Edit)
	int byte;            // byte in the 134-byte single patch
	int min, max;
	const char *const *choices; // null: a number
	int mask = 0xff;            // bits of the byte this parameter uses (bit fields)
	int shift = 0;
};

inline const char *const kWave[] = {"Off", "Pulse", "Wave", "Both", nullptr};
inline const char *const kWave2[] = {"Off", "Pulse", "Wave", "Both", "Noise", nullptr};
inline const char *const kLevers[] = {"Off", "Bend", "Vibrato", "Both", nullptr};
inline const char *const kKeyPorta[] = {"Keys", "Porta", nullptr};
inline const char *const kKeyPorta2[] = {"Off", "Porta", "Keys", nullptr}; // bit 0 portamento, bit 1 keyboard
inline const char *const kOffOn[] = {"Off", "On", nullptr};
inline const char *const kSync[] = {"Off", "Soft", "Medium", "Hard", nullptr};
inline const char *const kKeyMode[] = {"Reassign", "Rotate", "Unison", "Reassign Rob", nullptr};
inline const char *const kPortaMode[] = {"Const Speed", "Const Time", "Exponential", nullptr};
inline const char *const kLfoWave[] = {"Triangle", "Saw Up", "Saw Down", "Square", "Random", "Noise", "Sampled", nullptr};
inline const char *const kLfoTrig[] = {"Off", "Single", "Multi", "External", nullptr};
inline const char *const kEnvTrig[] = {"Single", "Single Reset", "Multi", "Multi Reset", "Ext Single", "Ext Single Reset",
                                       "Ext Multi", "Ext Multi Reset", nullptr};
inline const char *const kEnvMode[] = {"Normal", "DADR", "Free Run", "Both", nullptr};
inline const char *const kEnvLfo[] = {"Off", "Gated LFO 1", "LFO 1", nullptr}; // bit 0 gated, bit 1 LFO trigger (3 acts as 1)
inline const char *const kRampTrig[] = {"Single", "Multi", "Ext Single", "Ext Gated", nullptr};
inline const char *const kSource[] = {"Off", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "Vibrato", "Ramp 1", "Ramp 2",
                                      "Keyboard", "Portamento", "Tracking", "Kbd Gate", "Velocity", "Rel Velocity",
                                      "Pressure (Aftertouch)", "Pedal 1", "Pedal 2", "Lever 1 (Bend)", "Lever 2 (Mod Wheel)", "Lever 3", nullptr};
inline const char *const kDest[] = {"Off", "DCO 1 Freq", "DCO 1 PW", "DCO 1 Shape", "DCO 2 Freq", "DCO 2 PW", "DCO 2 Shape",
                                    "Mix", "VCF FM", "VCF Freq", "VCF Res", "VCA 1", "VCA 2", "ENV 1 Delay", "ENV 1 Attack",
                                    "ENV 1 Decay", "ENV 1 Release", "ENV 1 Amp", "ENV 2 Delay", "ENV 2 Attack", "ENV 2 Decay",
                                    "ENV 2 Release", "ENV 2 Amp", "ENV 3 Delay", "ENV 3 Attack", "ENV 3 Decay",
                                    "ENV 3 Release", "ENV 3 Amp", "LFO 1 Speed", "LFO 1 Amp", "LFO 2 Speed", "LFO 2 Amp",
                                    "Porta Time", nullptr};

constexpr int S = -63; // signed amounts: -63..+63

// clang-format off
inline const Param kParams[] = {
	// DCO 1
	{"dco1_freq",   "DCO 1 Freq",      "DCO 1",  0,  9, 0, 63, nullptr},
	{"dco1_lfo1",   "DCO 1 LFO 1 Mod", "DCO 1",  1, 86, S, 63, nullptr},
	{"dco1_sync",   "Sync",            "DCO 1",  2, 25, 0, 3, kSync},
	{"dco1_pw",     "DCO 1 PW",        "DCO 1",  3, 11, 0, 63, nullptr},
	{"dco1_pwlfo2", "DCO 1 PW LFO 2",  "DCO 1",  4, 87, S, 63, nullptr},
	{"dco1_shape",  "DCO 1 Shape",     "DCO 1",  5, 10, 0, 63, nullptr},
	{"dco1_wave",   "DCO 1 Wave",      "DCO 1",  6, 13, 0, 3, kWave},
	{"dco1_levers", "DCO 1 Levers",    "DCO 1",  7, 12, 0, 3, kLevers},
	{"dco1_porta",  "DCO 1 Keys/Porta","DCO 1",  8, 21, 0, 1, kKeyPorta},
	{"dco1_click",  "DCO 1 Click",     "DCO 1",  9, 22, 0, 1, kOffOn},
	// DCO 2
	{"dco2_freq",   "DCO 2 Freq",      "DCO 2", 10, 14, 0, 63, nullptr},
	{"dco2_lfo1",   "DCO 2 LFO 1 Mod", "DCO 2", 11, 88, S, 63, nullptr},
	{"dco2_detune", "DCO 2 Detune",    "DCO 2", 12, 19, S, 63, nullptr},
	{"dco2_pw",     "DCO 2 PW",        "DCO 2", 13, 16, 0, 63, nullptr},
	{"dco2_pwlfo2", "DCO 2 PW LFO 2",  "DCO 2", 14, 89, S, 63, nullptr},
	{"dco2_shape",  "DCO 2 Shape",     "DCO 2", 15, 15, 0, 63, nullptr},
	{"dco2_wave",   "DCO 2 Wave",      "DCO 2", 16, 18, 0, 4, kWave2},
	{"dco2_levers", "DCO 2 Levers",    "DCO 2", 17, 17, 0, 3, kLevers},
	{"dco2_porta",  "DCO 2 Keys/Porta","DCO 2", 18, 23, 0, 2, kKeyPorta2},
	{"dco2_click",  "DCO 2 Click",     "DCO 2", 19, 24, 0, 1, kOffOn},
	{"mix",         "Mix",             "DCO 2", 20, 20, 0, 63, nullptr},
	// VCF / VCA
	{"vcf_freq",    "VCF Freq",        "VCF",   21, 26, 0, 127, nullptr},
	{"vcf_env1",    "VCF ENV 1 Mod",   "VCF",   22, 90, S, 63, nullptr},
	{"vcf_press",   "VCF Pressure",    "VCF",   23, 91, S, 63, nullptr},
	{"vcf_res",     "VCF Resonance",   "VCF",   24, 27, 0, 63, nullptr},
	{"vcf_levers",  "VCF Levers",      "VCF",   25, 28, 0, 3, kLevers},
	{"vcf_keys",    "VCF Keys/Porta",  "VCF",   26, 29, 0, 2, kKeyPorta2},
	{"vca1",        "VCA 1",           "VCF",   27, 31, 0, 63, nullptr},
	{"vca1_vel",    "VCA 1 Velocity",  "VCF",   28, 92, S, 63, nullptr},
	{"vca2_env2",   "VCA 2 ENV 2",     "VCF",   29, 93, S, 63, nullptr},
	{"fm",          "FM Amount",       "VCF",   30, 30, 0, 63, nullptr},
	{"fm_env3",     "FM ENV 3",        "VCF",   31, 100, S, 63, nullptr},
	{"fm_press",    "FM Pressure",     "VCF",   32, 101, S, 63, nullptr},
	// Tracking, ramps, portamento, key mode
	{"trk_src",     "Track Source",    "MISC",  33, 76, 0, 20, kSource},
	{"trk1",        "Track Point 1",   "MISC",  34, 77, 0, 63, nullptr},
	{"trk2",        "Track Point 2",   "MISC",  35, 78, 0, 63, nullptr},
	{"trk3",        "Track Point 3",   "MISC",  36, 79, 0, 63, nullptr},
	{"trk4",        "Track Point 4",   "MISC",  37, 80, 0, 63, nullptr},
	{"trk5",        "Track Point 5",   "MISC",  38, 81, 0, 63, nullptr},
	{"ramp1_rate",  "Ramp 1 Rate",     "MISC",  40, 82, 0, 63, nullptr},
	{"ramp1_trig",  "Ramp 1 Trigger",  "MISC",  41, 83, 0, 3, kRampTrig},
	{"ramp2_rate",  "Ramp 2 Rate",     "MISC",  42, 84, 0, 63, nullptr},
	{"ramp2_trig",  "Ramp 2 Trigger",  "MISC",  43, 85, 0, 3, kRampTrig},
	{"porta_rate",  "Porta Rate",      "MISC",  44, 32, 0, 63, nullptr},
	{"porta_vel",   "Porta Velocity",  "MISC",  45, 99, S, 63, nullptr},
	{"porta_mode",  "Porta Mode",      "MISC",  46, 33, 0, 2, kPortaMode},
	{"legato",      "Legato",          "MISC",  47, 34, 0, 1, kOffOn},
	{"keymode",     "Key Mode",        "MISC",  48, 8, 0, 3, kKeyMode},
	// Envelopes (number base 50 / 60 / 70, byte base 49 / 58 / 67)
#define M1K_ENV(n, nb, bb) \
	{"env" #n "_delay", "ENV " #n " Delay",   "ENV " #n, nb + 0, bb + 1, 0, 63, nullptr}, \
	{"env" #n "_att",   "ENV " #n " Attack",  "ENV " #n, nb + 1, bb + 2, 0, 63, nullptr}, \
	{"env" #n "_dec",   "ENV " #n " Decay",   "ENV " #n, nb + 2, bb + 3, 0, 63, nullptr}, \
	{"env" #n "_sus",   "ENV " #n " Sustain", "ENV " #n, nb + 3, bb + 4, 0, 63, nullptr}, \
	{"env" #n "_rel",   "ENV " #n " Release", "ENV " #n, nb + 4, bb + 5, 0, 63, nullptr}, \
	{"env" #n "_amp",   "ENV " #n " Amp",     "ENV " #n, nb + 5, bb + 6, 0, 63, nullptr}, \
	{"env" #n "_vel",   "ENV " #n " Velocity","ENV " #n, nb + 6, 93 + n, S, 63, nullptr}, \
	{"env" #n "_trig",  "ENV " #n " Trigger", "ENV " #n, nb + 7, bb + 0, 0, 7, kEnvTrig}, \
	{"env" #n "_mode",  "ENV " #n " Mode",    "ENV " #n, nb + 8, bb + 8, 0, 3, kEnvMode}, \
	{"env" #n "_lfo",   "ENV " #n " LFO Trig","ENV " #n, nb + 9, bb + 7, 0, 2, kEnvLfo},
	M1K_ENV(1, 50, 49)
	M1K_ENV(2, 60, 58)
	M1K_ENV(3, 70, 67)
#undef M1K_ENV
	// LFOs
	{"lfo1_speed",  "LFO 1 Speed",     "LFO 1", 80, 35, 0, 63, nullptr},
	{"lfo1_press",  "LFO 1 Pressure",  "LFO 1", 81, 102, S, 63, nullptr},
	{"lfo1_wave",   "LFO 1 Wave",      "LFO 1", 82, 38, 0, 6, kLfoWave},
	{"lfo1_retrig", "LFO 1 Retrigger", "LFO 1", 83, 39, 0, 63, nullptr},
	{"lfo1_amp",    "LFO 1 Amp",       "LFO 1", 84, 41, 0, 63, nullptr},
	{"lfo1_ramp1",  "LFO 1 Ramp 1",    "LFO 1", 85, 97, S, 63, nullptr},
	{"lfo1_trig",   "LFO 1 Trigger",   "LFO 1", 86, 36, 0, 3, kLfoTrig},
	{"lfo1_lag",    "LFO 1 Lag",       "LFO 1", 87, 37, 0, 1, kOffOn},
	{"lfo1_sample", "LFO 1 Sample Src","LFO 1", 88, 40, 0, 20, kSource},
	{"lfo2_speed",  "LFO 2 Speed",     "LFO 2", 90, 42, 0, 63, nullptr},
	{"lfo2_keys",   "LFO 2 Keyboard",  "LFO 2", 91, 103, S, 63, nullptr},
	{"lfo2_wave",   "LFO 2 Wave",      "LFO 2", 92, 45, 0, 6, kLfoWave},
	{"lfo2_retrig", "LFO 2 Retrigger", "LFO 2", 93, 46, 0, 63, nullptr},
	{"lfo2_amp",    "LFO 2 Amp",       "LFO 2", 94, 48, 0, 63, nullptr},
	{"lfo2_ramp2",  "LFO 2 Ramp 2",    "LFO 2", 95, 98, S, 63, nullptr},
	{"lfo2_trig",   "LFO 2 Trigger",   "LFO 2", 96, 43, 0, 3, kLfoTrig},
	{"lfo2_lag",    "LFO 2 Lag",       "LFO 2", 97, 44, 0, 1, kOffOn},
	{"lfo2_sample", "LFO 2 Sample Src","LFO 2", 98, 47, 0, 20, kSource},
};
// clang-format on

constexpr int kNumParams = int(sizeof(kParams) / sizeof(kParams[0]));
constexpr int kMatrixSlots = 10;
constexpr int kMatrixByte = 104; // 10 x (source, amount, destination)

// Matrix slot parameter IDs: mod<n>_src / mod<n>_amt / mod<n>_dst, n = 1..10.

inline uint8_t to7(int v) { return uint8_t(v & 0x7f); }
// A patch byte as the parameter's value: signed amounts are stored 8-bit or 7-bit two's complement.
inline int fromByte(uint8_t b, int min)
{
	if (min >= 0)
		return int(b);
	int v = int(int8_t(b));
	if (v > 63)
		v -= 128;
	return v < -63 ? -63 : v;
}

} // namespace matrix1000::edit
