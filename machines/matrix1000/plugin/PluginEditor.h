#pragma once

#include "EditorPanel.h"
#include "HardwareView.h"
#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

// Hosts the hardware view, scaled to the window. The window keeps the view's aspect ratio; the
// scale is saved with the state.
class Matrix1000Editor : public juce::AudioProcessorEditor {
public:
	explicit Matrix1000Editor(Matrix1000Processor &);
	~Matrix1000Editor() override;

	void resized() override;

private:
	Matrix1000Processor &m_proc;
	matrix1000::HardwareView m_view;
	matrix1000::EditorPanel m_edit;
	// UNIT 1000: hides the editor panel (only the unit's own face) and shows it again.
	juce::TextButton m_toggle;
	matrix1000::EditorLook m_look;
	bool editorShown() const;
	void setEditorShown(bool);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Matrix1000Editor)
};
