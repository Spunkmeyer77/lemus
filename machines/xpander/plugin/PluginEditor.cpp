#include "PluginEditor.h"

XpanderEditor::XpanderEditor(XpanderProcessor &p) : AudioProcessorEditor(&p), m_proc(p), m_view(p), m_edit(p)
{
	addAndMakeVisible(m_view);
	addChildComponent(m_edit);
	// The toggle sits in the unit's bar, left of its "?" pill, so it is there with the panel hidden.
	m_toggle.setLookAndFeel(&m_look);
	m_toggle.setTooltip("Show or hide the UNIT XP editor panel");
	m_toggle.onClick = [this] { setEditorShown(!editorShown()); };
	addAndMakeVisible(m_toggle);
	setResizable(true, true);
	setEditorShown(editorShown()); // the size (JUCE: set last in the constructor)
}

XpanderEditor::~XpanderEditor() { m_toggle.setLookAndFeel(nullptr); }

bool XpanderEditor::editorShown() const { return bool(m_proc.params().state.getProperty("editorShown", true)); }

void XpanderEditor::setEditorShown(bool shown)
{
	// Read first: setting the limits resizes the window, which saves its scale.
	const double scale = double(m_proc.params().state.getProperty("scale", 1.0));
	m_proc.params().state.setProperty("editorShown", shown, nullptr);
	m_toggle.setButtonText(shown ? "HIDE EDITOR" : "SHOW EDITOR");
	m_edit.setVisible(shown);
	const int w = xpander::HardwareView::kWidth;
	const int h = xpander::HardwareView::kHeight + (shown ? xpander::EditorPanel::kHeight : 0);
	getConstrainer()->setFixedAspectRatio(0.0);
	setResizeLimits(w / 2, h / 2, w * 2, h * 2);
	getConstrainer()->setFixedAspectRatio(double(w) / h);
	setSize(juce::roundToInt(w * scale), juce::roundToInt(h * scale));
	resized();
}

void XpanderEditor::resized()
{
	if (getWidth() <= 0)
		return;
	const float scale = float(getWidth()) / float(xpander::HardwareView::kWidth);
	m_view.setBounds(0, 0, xpander::HardwareView::kWidth, xpander::HardwareView::kHeight);
	m_view.setTransform(juce::AffineTransform::scale(scale));
	// UNIT XP: the editing panel under the unit's face and its bar, at the same scale.
	m_edit.setBounds(0, xpander::HardwareView::kHeight, xpander::EditorPanel::kWidth, xpander::EditorPanel::kHeight);
	m_edit.setTransform(juce::AffineTransform::scale(scale));
	// In the unit's bar (pill height 26), left of the "?" pill.
	constexpr int tw = 120;
	const int tx = xpander::HardwareView::kWidth - 10 - 36 - 34 - 10 - tw; // the "?" pill: lemus::panel::Bar::help()
	m_toggle.setBounds(tx, xpander::HardwareView::kPanelHeight + 7, tw, 26);
	m_toggle.setTransform(juce::AffineTransform::scale(scale));
	m_proc.params().state.setProperty("scale", scale, nullptr);
}
