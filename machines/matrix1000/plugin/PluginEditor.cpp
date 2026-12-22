#include "PluginEditor.h"

Matrix1000Editor::Matrix1000Editor(Matrix1000Processor &p) : AudioProcessorEditor(&p), m_proc(p), m_view(p), m_edit(p)
{
	addAndMakeVisible(m_view);
	addChildComponent(m_edit);
	// The toggle sits in the unit's bar, left of its "?" pill, so it is there with the panel hidden.
	m_toggle.setLookAndFeel(&m_look);
	m_toggle.setTooltip("Show or hide the UNIT 1000 editor panel");
	m_toggle.onClick = [this] { setEditorShown(!editorShown()); };
	addAndMakeVisible(m_toggle);
	setResizable(true, true);
	setEditorShown(editorShown()); // the size (JUCE: set last in the constructor)
}

Matrix1000Editor::~Matrix1000Editor() { m_toggle.setLookAndFeel(nullptr); }

bool Matrix1000Editor::editorShown() const { return bool(m_proc.params().state.getProperty("editorShown", true)); }

void Matrix1000Editor::setEditorShown(bool shown)
{
	// Read first: setting the limits resizes the window, which saves its scale.
	const double scale = double(m_proc.params().state.getProperty("scale", 1.0));
	m_proc.params().state.setProperty("editorShown", shown, nullptr);
	m_toggle.setButtonText(shown ? "HIDE EDITOR" : "SHOW EDITOR");
	m_edit.setVisible(shown);
	const int w = matrix1000::HardwareView::kWidth;
	const int h = matrix1000::HardwareView::kHeight + (shown ? matrix1000::EditorPanel::kHeight : 0);
	getConstrainer()->setFixedAspectRatio(0.0);
	setResizeLimits(w / 2, h / 2, w * 2, h * 2);
	getConstrainer()->setFixedAspectRatio(double(w) / h);
	setSize(juce::roundToInt(w * scale), juce::roundToInt(h * scale));
	resized();
}

void Matrix1000Editor::resized()
{
	if (getWidth() <= 0)
		return;
	const float scale = float(getWidth()) / float(matrix1000::HardwareView::kWidth);
	m_view.setBounds(0, 0, matrix1000::HardwareView::kWidth, matrix1000::HardwareView::kHeight);
	m_view.setTransform(juce::AffineTransform::scale(scale));
	// UNIT 1000: the editing panel under the unit's face and its bar, at the same scale.
	m_edit.setBounds(0, matrix1000::HardwareView::kHeight, matrix1000::EditorPanel::kWidth, matrix1000::EditorPanel::kHeight);
	m_edit.setTransform(juce::AffineTransform::scale(scale));
	// In the unit's bar (y 120, pill height 26), left of the "?" pill.
	constexpr int tw = 120;
	const int tx = matrix1000::HardwareView::kWidth - 10 - 36 - 34 - 10 - tw; // the "?" pill: lemus::panel::Bar::help()
	m_toggle.setBounds(tx, matrix1000::HardwareView::kPanelHeight + 7, tw, 26);
	m_toggle.setTransform(juce::AffineTransform::scale(scale));
	m_proc.params().state.setProperty("scale", scale, nullptr);
}
