// UNIT 1000 (Transistor Labs fork): the PRESETS page. A browser over the unit's 1000 patches (their
// names, read from the unit) and the user's library; favourites, search, save, overwrite, rename,
// delete, SysEx import and export, and storing a sound into the unit's memory (000-199).
#pragma once

#include "PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace matrix1000 {

class PresetsPage : public juce::Component, private juce::TableListBoxModel, private juce::Timer {
public:
	explicit PresetsPage(Matrix1000Processor &);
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
	int getNumRows() override { return int(m_rows.size()); }
	void paintRowBackground(juce::Graphics &, int row, int w, int h, bool selected) override;
	void paintCell(juce::Graphics &, int row, int column, int w, int h, bool selected) override;
	void cellClicked(int row, int column, const juce::MouseEvent &) override;
	void selectedRowsChanged(int row) override;
	void timerCallback() override;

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

	Matrix1000Processor &m_proc;
	std::vector<Row> m_rows;
	Filter m_filter = All;
	juce::TableListBox m_table{"presets", this};
	juce::TextButton m_fAll{"ALL"}, m_fUnit{"UNIT"}, m_fLib{"MY PRESETS"}, m_fFav{"FAVOURITES"};
	juce::TextEditor m_search;
	juce::TextEditor m_name, m_matrixName, m_slot;
	juce::ComboBox m_category;
	juce::TextButton m_fav{"FAVOURITE"}, m_saveNew{"SAVE AS NEW"}, m_overwrite{"OVERWRITE"}, m_apply{"APPLY"},
		m_delete{"DELETE"}, m_import{"LOAD SYSEX"}, m_export{"EXPORT SYX"}, m_store{"STORE TO UNIT"},
		m_scan{"SCAN UNIT"}, m_read{"READ PATCH"};
	juce::Rectangle<int> m_boxList, m_boxEdit, m_boxUnit, m_boxFiles;
	juce::String m_status;
	bool m_confirmDelete = false, m_confirmStore = false;
	std::unique_ptr<juce::FileChooser> m_chooser;
};

} // namespace matrix1000
