// TR-6oh6 (Transistor Labs fork of Lemus's ro-drums-606): the strip under the panel, with what the
// 606 doesn't have. For each drum MUTE, SOLO, FLAM (off, on accented hits, on every hit) and OUT (an
// output of its own); the flams' spacing; QUALITY (ECO or HD); the maker, name and version.
#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>

namespace tr606 {

class MixStrip : public juce::Component {
public:
	static constexpr int kWidth = 1200, kHeight = 128;

	explicit MixStrip(TR606Processor &);
	juce::String tip(juce::Rectangle<float> &at) const; // for what the mouse is on, and where that is; empty: none
	void refresh(); // the panel's timer: repaints what changed (the drums' lamps)

	void paint(juce::Graphics &) override;
	void mouseMove(const juce::MouseEvent &) override;
	void mouseExit(const juce::MouseEvent &) override;
	void mouseDown(const juce::MouseEvent &) override;
	void mouseDrag(const juce::MouseEvent &) override;
	void mouseUp(const juce::MouseEvent &) override;
	void mouseDoubleClick(const juce::MouseEvent &) override;
	void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;

	enum Button { Mute, Solo, Flam, Out, kButtons };
	// Where things are, for the tests too.
	static juce::Rectangle<float> buttonArea(int voice, int button);
	static juce::Rectangle<float> qualityArea();
	static juce::Rectangle<float> knobArea();
	static juce::Rectangle<float> logoArea();

private:
	struct Hit {
		int voice = -1, button = -1;
		bool quality = false, knob = false, logo = false;
		bool operator==(const Hit &o) const
		{
			return voice == o.voice && button == o.button && quality == o.quality && knob == o.knob && logo == o.logo;
		}
	};
	static Hit hitAt(juce::Point<float>);
	juce::String tipFor(const Hit &) const;
	juce::RangedAudioParameter *param(const char *const *ids, int voice) const;
	static void step(juce::RangedAudioParameter *, bool back); // to its next value, round again

	TR606Processor &m_proc;
	std::unique_ptr<juce::Drawable> m_icon, m_wordmark;
	std::array<float, kVoices> m_lamp{};
	std::array<uint32_t, kVoices> m_hits{};
	uint16_t m_outsLive = 0;
	Hit m_hover;
	bool m_turning = false;
	float m_turnFrom = 0, m_turnY = 0;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixStrip)
};

} // namespace tr606
