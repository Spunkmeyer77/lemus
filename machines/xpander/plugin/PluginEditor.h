#pragma once

#include "EditorPanel.h"
#include "HardwareView.h"
#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

// Hosts the hardware view, scaled to the window. The window keeps the view's aspect ratio; the
// scale is saved with the state.
class XpanderEditor : public juce::AudioProcessorEditor {
public:
	explicit XpanderEditor(XpanderProcessor &);
	~XpanderEditor() override;

	void resized() override;

private:
	XpanderProcessor &m_proc;
	xpander::HardwareView m_view;
	xpander::EditorPanel m_edit;
	// UNIT XP: hides the editor panel (only the unit's own face) and shows it again.
	juce::TextButton m_toggle;
	xpander::EditorLook m_look;
	bool editorShown() const;
	void setEditorShown(bool);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XpanderEditor)
};
