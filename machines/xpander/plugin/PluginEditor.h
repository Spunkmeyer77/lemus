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
	// UNIT XP: the unit's face and the editor panel, each hidden and shown by its button in the bar
	// between them, which always stays. One of the two is always shown.
	juce::TextButton m_unitToggle, m_toggle;
	int height() const; // unscaled
	xpander::EditorLook m_look;
	bool shown(const char *what) const { return bool(m_proc.params().state.getProperty(what, true)); }
	void setShown(bool unit, bool editor);

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(XpanderEditor)
};
