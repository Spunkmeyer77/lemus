// UNIT XP: where main software 1.2 keeps what the editor needs, in the battery RAM ($0000-$5FFF).
// Measured on the running firmware; the ROMs are checked by their SHA1, so the addresses hold.
#pragma once

#include "EditParams.h"
#include "xpander/core/machine.h"

#include <algorithm>

namespace xpander::fw {

using Ram = std::array<uint8_t, MainBoard::kRamSize>;

constexpr int kEditBuffer = 0x5000; // the single patch being edited, 196 bytes as its dump has them
constexpr int kPage = 0x4141, kSub = 0x4143, kPageLast = 0x4178, kSubLast = 0x46c2; // the open page: the first and last written
constexpr int kProgram = 0x4142;    // the single patch selected
constexpr int kMulti = 0x483f;      // 1: MULTI PATCH mode
constexpr int kChannel = 0x5256;    // the basic channel, 0-15
constexpr int kTakesPrograms = 0x525b, kTakesSysex = 0x525d; // MIDI ENABLES: PATCH, SYSTEMX

constexpr int kPans = 0x5228;       // the voices' pan in SINGLE mode, 0-7 each

// A stored single patch: 130 bytes packed, and its name apart.
constexpr int kStored = 130, kNames = 0x5b50, kStoredName = 6, kPrograms = 100;
using Image = std::array<uint8_t, kStored + kStoredName>;

inline edit::Patch editBuffer(const Ram &r)
{
	edit::Patch p;
	std::copy_n(r.begin() + kEditBuffer, edit::kPatchBytes, p.begin());
	return p;
}
inline edit::Pans pans(const Ram &r)
{
	edit::Pans p;
	std::copy_n(r.begin() + kPans, p.size(), p.begin());
	return p;
}
// The PAN page leaves the last-written pair as it was.
inline bool pageOpen(const Ram &r, int page, int sub)
{
	return r[kPage] == page && r[kSub] == sub && (page == edit::kPanPage || (r[kPageLast] == page && r[kSubLast] == sub));
}
inline Image image(const Ram &r, int program)
{
	Image i;
	std::copy_n(r.begin() + program * kStored, kStored, i.begin());
	std::copy_n(r.begin() + kNames + program * kStoredName, kStoredName, i.begin() + kStored);
	return i;
}
inline void setImage(Ram &r, int program, const Image &i)
{
	std::copy_n(i.begin(), kStored, r.begin() + program * kStored);
	std::copy_n(i.begin() + kStored, kStoredName, r.begin() + kNames + program * kStoredName);
}

} // namespace xpander::fw
