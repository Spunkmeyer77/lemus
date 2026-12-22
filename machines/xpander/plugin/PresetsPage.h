// UNIT XP (Transistor Labs fork): the PRESETS page. A browser over the unit's 100 single patches and the user's library; favourites, search, save, overwrite, rename,
// delete, SysEx import and export, and storing a sound into the unit's memory (00-99).
#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace xpander {

class PresetsPage : public juce::Component, private juce::TableListBoxModel, private juce::Timer {
public:
	explicit PresetsPage(XpanderProcessor &);
	~PresetsPage() override;
	void paint(juce::Graphics &) override;
	void resized() override;
	void visibilityChanged() override;

	// The header's arrows: the next or previous preset in the list as it is filtered.
	void step(int direction);
	void refresh();

private:
	enum Filter { All, Unit, Library, Favourites };
	struct Row {
		bool library;
		int index; // library entry, or unit patch number
	};
	void timerCallback() override; // reads the unit's patches, a few at a time
	int getNumRows() override { return int(m_rows.size()); }
	void paintRowBackground(juce::Graphics &, int row, int w, int h, bool selected) override;
	void paintCell(juce::Graphics &, int row, int column, int w, int h, bool selected) override;
	void cellClicked(int row, int column, const juce::MouseEvent &) override;
	void selectedRowsChanged(int row) override;

	void setFilter(Filter);
	void load(int row);
	void showSelection();
	bool favourite(const Row &) const;
	void toggleFavourite(const Row &);
	juce::String nameOf(const Row &) const;
	void status(const juce::String &);
	void saveNew();
	void overwrite();
	void apply();
	void remove();
	void importSysex();
	void exportSysex();
	void store();

	XpanderProcessor &m_proc;
	std::vector<Row> m_rows;
	Filter m_filter = All;
	juce::TableListBox m_table{"presets", this};
	juce::TextButton m_fAll{"ALL"}, m_fUnit{"UNIT"}, m_fLib{"MY PRESETS"}, m_fFav{"FAVOURITES"};
	juce::TextEditor m_search;
	juce::TextEditor m_name, m_unitName, m_slot;
	juce::ComboBox m_category;
	juce::TextButton m_fav{"FAVOURITE"}, m_saveNew{"SAVE AS NEW"}, m_overwrite{"OVERWRITE"}, m_apply{"APPLY"},
		m_delete{"DELETE"}, m_import{"LOAD SYSEX"}, m_export{"EXPORT SYX"}, m_store{"STORE TO UNIT"};
	juce::Rectangle<int> m_boxList, m_boxEdit, m_boxUnit, m_boxFiles;
	juce::String m_status;
	bool m_confirmDelete = false, m_confirmStore = false, m_reading = false;
	std::unique_ptr<juce::FileChooser> m_chooser;
};

} // namespace xpander
