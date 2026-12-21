// Matrix Editor (Transistor Labs fork): the editing panel under the Matrix-1000's face. Every sound
// parameter of the patch as a knob or a selector, on four pages, attached to the host parameters
// (PluginProcessor: each edit goes into the firmware as Remote Parameter Edit SysEx).
#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace matrix1000 {

namespace tl {
inline const juce::Colour bg{0xff131417}, panel{0xff1c1e23}, box{0xff23262c}, line{0xff343842}, accent{0xffffdc12},
	ink{0xffe8eaee}, dim{0xff8d94a0}, knob{0xff2c3038}, knobTop{0xff3b404a};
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
	void showPageForTests(int page) // 0-3 the pages, 4 the About box
	{
		if (page < 4)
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
	void showPage(int);
	void timerCallback() override;

	Matrix1000Processor &m_proc;
	EditorLook m_look;
	std::vector<Page> m_pages;
	int m_page = 0;
	juce::TextButton m_read{"READ PATCH"}, m_about{"ABOUT"};
	std::unique_ptr<juce::Drawable> m_icon, m_word;
	bool m_showAbout = false, m_lastKnown = false;
	juce::Rectangle<int> m_aboutBox, m_linkStore, m_linkMail, m_linkSource;
};

} // namespace matrix1000
