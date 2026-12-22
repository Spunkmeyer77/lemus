// UNIT XP (Transistor Labs fork): the editing panel under the Xpander's face. Every parameter of the
// single patch on five pages, RANDOM and PRESETS, attached to the host parameters (PluginProcessor sends the edits). A
// right click on a control learns a MIDI controller.
#pragma once

#include "PluginProcessor.h"
#include "PresetsPage.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace xpander {

namespace tl {
// The Xpander's own colours (docs/panel.json).
inline const juce::Colour bg{0xff45464a}, head{0xff1f1f21}, box{0xff37383c}, line{0xff26272a}, bar{0xff526291}, ink{0xffe8e6df},
	dim{0xffa3a4a5}, green{0xffb4bb8c}, cyan{0xffc6d6dc}, cap{0xff2e2e30}, vfd{0xff12352a}, vfdLit{0xff3cffd0}, red{0xffff3a2e};
}

class EditorLook : public juce::LookAndFeel_V4 {
public:
	EditorLook();
	void drawRotarySlider(juce::Graphics &, int x, int y, int w, int h, float pos, float start, float end, juce::Slider &) override;
	void drawComboBox(juce::Graphics &, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox &) override;
	juce::Font getComboBoxFont(juce::ComboBox &) override;
	void positionComboBoxText(juce::ComboBox &, juce::Label &) override;
	void drawPopupMenuBackground(juce::Graphics &, int w, int h) override;
	void drawButtonBackground(juce::Graphics &, juce::Button &, const juce::Colour &, bool over, bool down) override;
	void drawButtonText(juce::Graphics &, juce::TextButton &, bool, bool) override;
	juce::Font getTextButtonFont(juce::TextButton &, int h) override;
};

// One control: a knob, a selector or a switch, whichever its parameter is.
class Control : public juce::Component {
public:
	Control(XpanderProcessor &, const juce::String &id, const juce::String &label);
	void resized() override;
	void paint(juce::Graphics &) override;
	void mouseDown(const juce::MouseEvent &) override;
	void refresh(); // the MIDI mark
	const juce::String &id() const { return m_id; }

private:
	void menu();
	XpanderProcessor &m_proc;
	juce::String m_id, m_label, m_mark;
	std::unique_ptr<juce::Slider> m_slider;
	std::unique_ptr<juce::ComboBox> m_combo;
	std::unique_ptr<juce::TextButton> m_switch;
	std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_sa;
	std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> m_ca;
	std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> m_ba;
};

class EditorPanel : public juce::Component, private juce::Timer {
public:
	static constexpr int kWidth = 1514, kHeight = 452, kHeader = 46;
	explicit EditorPanel(XpanderProcessor &);
	~EditorPanel() override;
	void paint(juce::Graphics &) override;
	void paintOverChildren(juce::Graphics &) override;
	void mouseDown(const juce::MouseEvent &) override;
	void mouseMove(const juce::MouseEvent &) override;
	void showPageForTests(int page) // 0-6 the pages, 7 the About box
	{
		if (page < 7)
			showPage(page);
		else
			m_about.onClick();
	}

private:
	struct Box {
		int page;
		juce::String title;
		juce::Rectangle<int> area;
		int row = -1; // a matrix row
	};
	Control *add(int page, const juce::String &id, juce::Rectangle<int> r, const juce::String &label = {});
	void build();
	void buildRandom();
	void showPage(int);
	void timerCallback() override;

	XpanderProcessor &m_proc;
	EditorLook m_look;
	std::vector<Box> m_boxes;
	std::vector<std::pair<int, std::unique_ptr<Control>>> m_controls;
	std::vector<std::unique_ptr<juce::TextButton>> m_tabs;
	int m_page = 0;
	juce::TextButton m_about{"ABOUT"};
	juce::TextButton m_prev{juce::String::fromUTF8("\xe2\x97\x80")}, m_next{juce::String::fromUTF8("\xe2\x96\xb6")};
	std::unique_ptr<PresetsPage> m_presets;
	std::vector<std::unique_ptr<juce::TextButton>> m_rSections;
	std::vector<std::unique_ptr<juce::TextButton>> m_panButtons;
	juce::Slider m_rAmount{juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow};
	juce::TextButton m_rPlayable{"KEEP IT PLAYABLE"}, m_rRoll{"RANDOMIZE"}, m_rUndo{"UNDO"};
	std::unique_ptr<juce::Drawable> m_icon, m_word;
	bool m_showAbout = false;
	juce::String m_shown;
	juce::uint32 m_shownRefused = 0;
	juce::Rectangle<int> m_linkStore, m_linkMail, m_linkSource;
};

} // namespace xpander
