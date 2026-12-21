#include "PluginEditor.h"

Matrix1000Editor::Matrix1000Editor(Matrix1000Processor &p) : AudioProcessorEditor(&p), m_proc(p), m_view(p), m_edit(p)
{
	// Read first: setting the limits resizes the window, which saves its scale.
	const double scale = double(m_proc.params().state.getProperty("scale", 1.0));
	constexpr int w = matrix1000::HardwareView::kWidth,
	              h = matrix1000::HardwareView::kHeight + matrix1000::EditorPanel::kHeight;
	addAndMakeVisible(m_view);
	addAndMakeVisible(m_edit);
	setResizable(true, true);
	setResizeLimits(w / 2, h / 2, w * 2, h * 2);
	getConstrainer()->setFixedAspectRatio(double(w) / h);
	// JUCE: setSize last in the editor's constructor.
	setSize(juce::roundToInt(w * scale), juce::roundToInt(h * scale));
}

void Matrix1000Editor::resized()
{
	if (getWidth() <= 0)
		return;
	const float scale = float(getWidth()) / float(matrix1000::HardwareView::kWidth);
	m_view.setBounds(0, 0, matrix1000::HardwareView::kWidth, matrix1000::HardwareView::kHeight);
	m_view.setTransform(juce::AffineTransform::scale(scale));
	// Matrix Editor: the editing panel under the unit's face and its bar, at the same scale.
	m_edit.setBounds(0, matrix1000::HardwareView::kHeight, matrix1000::EditorPanel::kWidth, matrix1000::EditorPanel::kHeight);
	m_edit.setTransform(juce::AffineTransform::scale(scale));
	m_proc.params().state.setProperty("scale", scale, nullptr);
}
