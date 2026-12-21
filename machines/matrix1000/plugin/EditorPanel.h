// UNIT 1000 (Transistor Labs fork): the editing panel under the Matrix-1000's face. Every sound
// parameter of the patch as a knob or a selector, on four pages, attached to the host parameters
// (PluginProcessor: each edit goes into the firmware as Remote Parameter Edit SysEx).
#pragma once

#include "PluginProcessor.h"
#include "PresetsPage.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace matrix1000 {

namespace tl {
// The Matrix-1000's own colours (docs/panel.json): black face, white legends, Oberheim blue.
inline const juce::Colour bg{0xff1c1c1f}, panel{0xff0e0e10}, box{0xff141416}, line{0xff2b2b2e}, accent{0xff3b6ccc},
	ink{0xffe9e9e6}, dim{0xff9a9a96}, knob{0xff2b2b2e}, knobTop{0xff3a3a3e};
}

class EditorLook : public juce::LookAndFeel_V4 {
public:
	EditorLook();
	void drawRotarySlider(juce::Graphics &, int x, int y, int w, int h, float pos, float start, float end, juce::Slider &) override;
	void drawLinearSlider(juce::Graphics &, int x, int y, int w, int h, float pos, float min, float max, juce::Slider::SliderStyle,
	                      juce::Slider &) override;
	void drawComboBox(juce::Graphics &, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox &) override;
	juce::Font getComboBoxFont(juce::ComboBox &) override;
	void positionComboBoxText(juce::ComboBox &, juce::Label &) override;
	void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
	void drawButtonBackground(juce::Graphics &, juce::Button &, const juce::Colour &, bool over, bool down) override;
	juce::Font getTextButtonFont(juce::TextButton &, int h) override;
};

// One control: a knob or a selector, its name above, its value below (knobs).
class Control : public juce::Component {
public:
	Control(juce::AudioProcessorValueTreeState &, const juce::String &id, const juce::String &label);
	void resized() override;
	void paint(juce::Graphics &) override;

private:
	juce::String m_label;
	std::unique_ptr<juce::Slider> m_slider;
	std::unique_ptr<juce::ComboBox> m_combo;
	std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_sa;
	std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> m_ca;
};

class EditorPanel : public juce::Component, private juce::Timer {
public:
	static constexpr int kWidth = 1255, kHeight = 412, kHeader = 46;
	explicit EditorPanel(Matrix1000Processor &);
	~EditorPanel() override;
	void paint(juce::Graphics &) override;
	void paintOverChildren(juce::Graphics &) override;
	void resized() override;
	void mouseDown(const juce::MouseEvent &) override;
	void mouseMove(const juce::MouseEvent &) override;
	bool aboutShownForTests() const { return m_showAbout; }
	void showPageForTests(int page) // 0-5 the pages, 6 the About box
	{
		if (page < 6)
			showPage(page);
		else
			m_about.onClick();
	}

private:
	struct Section {
		juce::String title;
		int cols;
		std::vector<std::unique_ptr<Control>> controls;
		juce::Rectangle<int> area;
	};
	struct Page {
		juce::String name;
		std::vector<Section> sections;
		std::unique_ptr<juce::TextButton> tab;
	};
	void build();
	void buildRandom();
	void layoutRandom();
	void showRandom(bool);
	void showPage(int);
	void timerCallback() override;

	Matrix1000Processor &m_proc;
	EditorLook m_look;
	std::vector<Page> m_pages;
	int m_page = 0;
	juce::TextButton m_read{"READ PATCH"}, m_about{"ABOUT"};
	// PRESETS page and the header's preset display
	std::unique_ptr<PresetsPage> m_presets;
	juce::TextButton m_prev{juce::String::fromUTF8("\xe2\x97\x80")}, m_next{juce::String::fromUTF8("\xe2\x96\xb6")};
	juce::Rectangle<int> m_presetName;
	// RANDOM page
	std::vector<std::unique_ptr<juce::TextButton>> m_rSections;
	juce::Slider m_rAmount{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow};
	juce::TextButton m_rPlayable{"KEEP IT PLAYABLE"}, m_rRoll{"RANDOMIZE"}, m_rUndo{"UNDO"};
	juce::Rectangle<int> m_rBoxSections, m_rBoxAmount, m_rBoxRoll;
	std::unique_ptr<juce::Drawable> m_icon, m_word;
	bool m_showAbout = false, m_lastKnown = false;
	juce::Rectangle<int> m_aboutBox, m_linkStore, m_linkMail, m_linkSource;
};

} // namespace matrix1000
