#include "PresetsPage.h"
#include "EditorPanel.h"

namespace xpander {

namespace {
using presets::Patch;
enum Col { ColFav = 1, ColNo, ColName, ColCat, ColSource };

juce::Font font(float h, bool bold = false)
{
	return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}

void styleEditor(juce::TextEditor &e)
{
	e.setColour(juce::TextEditor::backgroundColourId, tl::cap);
	e.setColour(juce::TextEditor::textColourId, tl::ink);
	e.setColour(juce::TextEditor::outlineColourId, tl::line);
	e.setColour(juce::TextEditor::focusedOutlineColourId, tl::bar);
	e.setColour(juce::CaretComponent::caretColourId, tl::ink);
	e.setFont(font(13.0f));
	e.setIndents(8, 6);
}
} // namespace

PresetsPage::PresetsPage(XpanderProcessor &p) : m_proc(p)
{
	for (auto *b : {&m_fAll, &m_fUnit, &m_fLib, &m_fFav}) {
		b->setClickingTogglesState(false);
		addAndMakeVisible(*b);
	}
	m_fAll.onClick = [this] { setFilter(All); };
	m_fUnit.onClick = [this] { setFilter(Unit); };
	m_fLib.onClick = [this] { setFilter(Library); };
	m_fFav.onClick = [this] { setFilter(Favourites); };

	styleEditor(m_search);
	m_search.setTextToShowWhenEmpty("Search names...", tl::dim);
	m_search.onTextChange = [this] { refresh(); };
	addAndMakeVisible(m_search);

	m_table.setColour(juce::ListBox::backgroundColourId, tl::box);
	m_table.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, tl::bar);
	m_table.setRowHeight(22);
	m_table.setHeaderHeight(22);
	auto &h = m_table.getHeader();
	h.addColumn(juce::String::fromUTF8("\xe2\x98\x85"), ColFav, 30, 30, 30, juce::TableHeaderComponent::notResizableOrSortable);
	h.addColumn("No.", ColNo, 56, 40, 80, juce::TableHeaderComponent::notResizableOrSortable);
	h.addColumn("Name", ColName, 300, 100, 500, juce::TableHeaderComponent::notResizableOrSortable);
	h.addColumn("Category", ColCat, 110, 60, 200, juce::TableHeaderComponent::notResizableOrSortable);
	h.addColumn("Source", ColSource, 100, 60, 200, juce::TableHeaderComponent::notResizableOrSortable);
	h.setColour(juce::TableHeaderComponent::backgroundColourId, tl::head);
	h.setColour(juce::TableHeaderComponent::textColourId, tl::dim);
	h.setColour(juce::TableHeaderComponent::outlineColourId, tl::line);
	addAndMakeVisible(m_table);

	styleEditor(m_name);
	m_name.setTextToShowWhenEmpty("Preset name", tl::dim);
	styleEditor(m_unitName);
	m_unitName.setTextToShowWhenEmpty("8 CHARS", tl::dim);
	m_unitName.setInputRestrictions(8, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 -+/.:!?#&*()");
	styleEditor(m_slot);
	m_slot.setInputRestrictions(2, "0123456789");
	m_slot.setText("00");
	m_slot.setJustification(juce::Justification::centred);
	for (auto *e : {&m_name, &m_unitName, &m_slot})
		addAndMakeVisible(*e);
	for (const auto &c : presets::Library::categories())
		m_category.addItem(c.isEmpty() ? "(none)" : c, m_category.getNumItems() + 1);
	m_category.setSelectedItemIndex(0, juce::dontSendNotification);
	addAndMakeVisible(m_category);

	m_fav.setClickingTogglesState(true);
	m_fav.onClick = [this] {
		const int r = m_table.getSelectedRow();
		if (r >= 0 && r < int(m_rows.size()) && favourite(m_rows[size_t(r)]) != m_fav.getToggleState())
			toggleFavourite(m_rows[size_t(r)]);
	};
	m_saveNew.getProperties().set("primary", true);
	m_saveNew.onClick = [this] { saveNew(); };
	m_overwrite.onClick = [this] { overwrite(); };
	m_apply.onClick = [this] { apply(); };
	m_delete.onClick = [this] { remove(); };
	m_import.onClick = [this] { importSysex(); };
	m_export.onClick = [this] { exportSysex(); };
	m_store.onClick = [this] { store(); };
	for (auto *b : {&m_fav, &m_saveNew, &m_overwrite, &m_apply, &m_delete, &m_import, &m_export, &m_store})
		addAndMakeVisible(*b);

	m_fav.setTooltip("Mark the selected preset as a favourite");
	m_store.setTooltip("Store the sound you hear into the unit's memory, programs 00-99");
	setFilter(All);
}

PresetsPage::~PresetsPage() { m_table.setModel(nullptr); }

void PresetsPage::visibilityChanged()
{
	if (isVisible()) {
		refresh();
		startTimer(40);
	} else
		stopTimer();
}

void PresetsPage::timerCallback()
{
	const bool more = m_proc.readUnitPatches(12);
	if (m_reading && !more)
		refresh(); // all there: the search and the names settle
	else if (more)
		m_table.repaint();
	m_reading = more;
}

void PresetsPage::setFilter(Filter f)
{
	m_filter = f;
	m_fAll.setToggleState(f == All, juce::dontSendNotification);
	m_fUnit.setToggleState(f == Unit, juce::dontSendNotification);
	m_fLib.setToggleState(f == Library, juce::dontSendNotification);
	m_fFav.setToggleState(f == Favourites, juce::dontSendNotification);
	refresh();
}

juce::String PresetsPage::nameOf(const Row &r) const
{
	auto &lib = m_proc.library();
	if (r.library)
		return lib.entries()[size_t(r.index)].name;
	const auto n = presets::nameOf(m_proc.unitPatches()[size_t(r.index)]);
	return n.isNotEmpty() ? n : juce::String(m_proc.unitPatchRead(r.index) ? "(no name)" : "...");
}

bool PresetsPage::favourite(const Row &r) const
{
	auto &lib = m_proc.library();
	return r.library ? lib.entries()[size_t(r.index)].favourite : lib.unitFavourites.count(r.index) != 0;
}

void PresetsPage::toggleFavourite(const Row &r)
{
	auto &lib = m_proc.library();
	if (r.library) {
		const auto &e = lib.entries()[size_t(r.index)];
		lib.update(r.index, e.name, e.category, !e.favourite);
	} else {
		if (lib.unitFavourites.count(r.index) != 0)
			lib.unitFavourites.erase(r.index);
		else
			lib.unitFavourites.insert(r.index);
		lib.saveIndex();
	}
	if (m_filter == Favourites)
		refresh();
	else
		m_table.repaint();
	showSelection();
}

void PresetsPage::refresh()
{
	auto &lib = m_proc.library();
	const auto q = m_search.getText().trim();
	auto keep = [&](const Row &r) {
		if (m_filter == Favourites && !favourite(r))
			return false;
		return q.isEmpty() || nameOf(r).containsIgnoreCase(q) ||
		       (r.library && lib.entries()[size_t(r.index)].category.containsIgnoreCase(q)) ||
		       (!r.library && juce::String(r.index).paddedLeft('0', 2).startsWith(q));
	};
	m_rows.clear();
	if (m_filter != Unit)
		for (int i = 0; i < int(lib.entries().size()); ++i)
			if (keep({true, i}))
				m_rows.push_back({true, i});
	if (m_filter != Library)
		for (int i = 0; i < fw::kPrograms; ++i)
			if (keep({false, i}))
				m_rows.push_back({false, i});
	m_table.updateContent();
	m_table.repaint();
	showSelection();
}

void PresetsPage::paintRowBackground(juce::Graphics &g, int row, int w, int h, bool selected)
{
	g.setColour(selected ? tl::bar.withAlpha(0.55f) : (row % 2 ? tl::box : tl::box.brighter(0.04f)));
	g.fillRect(0, 0, w, h);
}

void PresetsPage::paintCell(juce::Graphics &g, int row, int column, int w, int h, bool)
{
	if (row < 0 || row >= int(m_rows.size()))
		return;
	const auto &r = m_rows[size_t(row)];
	auto &lib = m_proc.library();
	juce::String text;
	auto colour = tl::ink;
	switch (column) {
		case ColFav:
			text = favourite(r) ? juce::String::fromUTF8("\xe2\x98\x85") : juce::String::fromUTF8("\xe2\x98\x86");
			colour = favourite(r) ? tl::vfdLit : tl::dim;
			break;
		case ColNo: text = r.library ? "-" : juce::String(r.index).paddedLeft('0', 2); colour = tl::dim; break;
		case ColName: text = nameOf(r); break;
		case ColCat: text = r.library ? lib.entries()[size_t(r.index)].category : ""; colour = tl::dim; break;
		case ColSource: text = r.library ? "My presets" : "Unit"; colour = tl::dim; break;
		default: break;
	}
	g.setColour(colour);
	g.setFont(font(column == ColFav ? 17.0f : 13.0f, column == ColName));
	g.drawText(text, 6, 0, w - 8, h, column == ColFav ? juce::Justification::centred : juce::Justification::centredLeft);
}

void PresetsPage::cellClicked(int row, int column, const juce::MouseEvent &)
{
	if (row < 0 || row >= int(m_rows.size()))
		return;
	if (column == ColFav) {
		toggleFavourite(m_rows[size_t(row)]);
		return;
	}
	load(row);
}

void PresetsPage::selectedRowsChanged(int row)
{
	showSelection();
	juce::ignoreUnused(row);
}

void PresetsPage::load(int row)
{
	if (row < 0 || row >= int(m_rows.size()))
		return;
	const auto &r = m_rows[size_t(row)];
	auto &lib = m_proc.library();
	// A unit patch is selected on the unit; a library preset goes into the edit buffer, the unit's own
	// programs untouched.
	if (r.library)
		m_proc.loadPatch(lib.entries()[size_t(r.index)].patch);
	else
		m_proc.selectUnitPatch(r.index);
	m_proc.currentPreset = r.library ? r.index : -1;
	m_proc.currentUnitPatch = r.library ? -1 : r.index;
	m_proc.currentName = (r.library ? "" : juce::String(r.index).paddedLeft('0', 2) + "  ") + nameOf(r);
	if (m_proc.onPresetChanged)
		m_proc.onPresetChanged();
	m_table.selectRow(row, false, true);
	showSelection();
	status("Loaded " + m_proc.currentName.trim() + " into the edit buffer.");
}

void PresetsPage::step(int direction)
{
	if (m_rows.empty())
		refresh();
	if (m_rows.empty())
		return;
	int row = m_table.getSelectedRow();
	row = (row < 0 ? (direction > 0 ? 0 : int(m_rows.size()) - 1) : (row + direction + int(m_rows.size())) % int(m_rows.size()));
	load(row);
	m_table.scrollToEnsureRowIsOnscreen(row);
}

void PresetsPage::showSelection()
{
	const int row = m_table.getSelectedRow();
	const bool has = row >= 0 && row < int(m_rows.size());
	const bool lib = has && m_rows[size_t(row)].library;
	auto &l = m_proc.library();
	if (has) {
		const auto &r = m_rows[size_t(row)];
		m_name.setText(nameOf(r), false);
		const Patch &p = r.library ? l.entries()[size_t(r.index)].patch : m_proc.unitPatches()[size_t(r.index)];
		m_unitName.setText(presets::nameOf(p), false);
		const int cat = lib ? juce::jmax(0, presets::Library::categories().indexOf(l.entries()[size_t(r.index)].category)) : 0;
		m_category.setSelectedItemIndex(cat, juce::dontSendNotification);
		m_fav.setToggleState(favourite(r), juce::dontSendNotification);
		if (!r.library)
			m_slot.setText(juce::String(r.index).paddedLeft('0', 2), false);
	}
	m_fav.setEnabled(has);
	m_overwrite.setEnabled(lib);
	m_apply.setEnabled(lib);
	m_delete.setEnabled(lib);
	m_category.setEnabled(true);
	m_confirmDelete = m_confirmStore = false;
	m_delete.setButtonText("DELETE");
	m_store.setButtonText("STORE TO UNIT");
}

void PresetsPage::status(const juce::String &s)
{
	m_status = s;
	repaint(m_boxFiles);
}

void PresetsPage::saveNew()
{
	const auto name = m_name.getText().trim();
	const auto unitName = m_unitName.getText().trim();
	const auto cat = m_category.getSelectedItemIndex() > 0 ? m_category.getText() : juce::String();
	status("Saving...");
	m_proc.fetchPatch([this, name, unitName, cat](const Patch &got) {
		Patch p = got;
		presets::setName(p, unitName.isNotEmpty() ? unitName : name);
		const int i = m_proc.library().add(name, cat, p);
		m_proc.currentPreset = i;
		m_proc.currentName = m_proc.library().entries()[size_t(i)].name;
		if (m_proc.onPresetChanged)
			m_proc.onPresetChanged();
		refresh();
		for (int r = 0; r < int(m_rows.size()); ++r)
			if (m_rows[size_t(r)].library && m_rows[size_t(r)].index == i) {
				m_table.selectRow(r);
				m_table.scrollToEnsureRowIsOnscreen(r);
			}
		status("Saved \"" + m_proc.currentName + "\" to My presets.");
	});
}

void PresetsPage::overwrite()
{
	const int row = m_table.getSelectedRow();
	if (row < 0 || row >= int(m_rows.size()) || !m_rows[size_t(row)].library)
		return;
	const int i = m_rows[size_t(row)].index;
	const auto unitName = m_unitName.getText().trim();
	m_proc.fetchPatch([this, i, unitName](const Patch &got) {
		Patch p = got;
		if (unitName.isNotEmpty())
			presets::setName(p, unitName);
		m_proc.library().replacePatch(i, p);
		apply();
		status("Overwrote \"" + m_proc.library().entries()[size_t(i)].name + "\" with the sound you hear.");
	});
}

void PresetsPage::apply()
{
	const int row = m_table.getSelectedRow();
	if (row < 0 || row >= int(m_rows.size()) || !m_rows[size_t(row)].library)
		return;
	const int i = m_rows[size_t(row)].index;
	auto &lib = m_proc.library();
	const auto cat = m_category.getSelectedItemIndex() > 0 ? m_category.getText() : juce::String();
	auto name = m_name.getText().trim();
	if (name.isEmpty())
		name = lib.entries()[size_t(i)].name;
	lib.update(i, name, cat, m_fav.getToggleState());
	// The 8-character name inside the patch too.
	Patch p = lib.entries()[size_t(i)].patch;
	if (m_unitName.getText().trim().isNotEmpty() && presets::nameOf(p) != m_unitName.getText().trim().toUpperCase()) {
		presets::setName(p, m_unitName.getText().trim());
		lib.replacePatch(i, p);
	}
	m_table.repaint();
	status("Updated \"" + name + "\".");
}

void PresetsPage::remove()
{
	const int row = m_table.getSelectedRow();
	if (row < 0 || row >= int(m_rows.size()) || !m_rows[size_t(row)].library)
		return;
	if (!m_confirmDelete) {
		m_confirmDelete = true;
		m_delete.setButtonText("CONFIRM DELETE");
		status("Click CONFIRM DELETE to remove this preset from My presets.");
		return;
	}
	const auto name = m_proc.library().entries()[size_t(m_rows[size_t(row)].index)].name;
	m_proc.library().remove(m_rows[size_t(row)].index);
	m_proc.currentPreset = -1;
	refresh();
	status("Deleted \"" + name + "\".");
}

void PresetsPage::importSysex()
{
	m_chooser = std::make_unique<juce::FileChooser>("Load an Xpander / Matrix-12 SysEx file", juce::File(), "*.syx;*.SYX;*.mid");
	m_chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
	                       [this](const juce::FileChooser &fc) {
		                       const auto f = fc.getResult();
		                       if (f == juce::File())
			                       return;
		                       juce::MemoryBlock mb;
		                       if (!f.loadFileAsData(mb)) {
			                       status("Couldn't read " + f.getFileName() + ".");
			                       return;
		                       }
		                       const auto patches = presets::parseFile(mb);
		                       if (patches.empty()) {
			                       status(f.getFileName() + " has no Xpander single patches.");
			                       return;
		                       }
		                       auto &lib = m_proc.library();
		                       int first = -1;
		                       for (size_t k = 0; k < patches.size(); ++k) {
			                       auto name = presets::nameOf(patches[k]);
			                       if (name.isEmpty())
				                       name = f.getFileNameWithoutExtension() + " " + juce::String(int(k) + 1);
			                       const int i = lib.add(name, {}, patches[k]);
			                       if (first < 0)
				                       first = i;
		                       }
		                       setFilter(Library);
		                       for (int r = 0; r < int(m_rows.size()); ++r)
			                       if (m_rows[size_t(r)].index == first) {
				                       load(r);
				                       m_table.scrollToEnsureRowIsOnscreen(r);
				                       break;
			                       }
		                       status("Imported " + juce::String(int(patches.size())) + " patch" + (patches.size() == 1 ? "" : "es") +
		                              " from " + f.getFileName() + " into My presets.");
	                       });
}

void PresetsPage::exportSysex()
{
	const auto base = juce::File::createLegalFileName(m_name.getText().trim().isNotEmpty() ? m_name.getText().trim() : "UNIT XP patch");
	m_chooser = std::make_unique<juce::FileChooser>("Export the sound you hear as SysEx",
	                                                juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile(base + ".syx"), "*.syx");
	m_chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
	                       [this](const juce::FileChooser &fc) {
		                       auto f = fc.getResult();
		                       if (f == juce::File())
			                       return;
		                       if (!f.hasFileExtension(".syx"))
			                       f = f.withFileExtension(".syx");
		                       const auto unitName = m_unitName.getText().trim();
		                       m_proc.fetchPatch([this, f, unitName](const Patch &got) {
			                       Patch p = got;
			                       if (unitName.isNotEmpty())
				                       presets::setName(p, unitName);
			                       const auto bytes = presets::sysex(p, 0);
			                       if (f.replaceWithData(bytes.data(), bytes.size()))
				                       status("Exported " + f.getFileName() + ".");
			                       else
				                       status("Couldn't write " + f.getFileName() + ".");
		                       });
	                       });
}

void PresetsPage::store()
{
	const int slot = m_slot.getText().getIntValue();
	if (m_slot.getText().isEmpty())
		return;
	if (m_proc.memoryProtect()) {
		status("MEMORY PROTECT is on: switch it off on the unit's REAR.");
		return;
	}
	const auto slotText = juce::String(slot).paddedLeft('0', 2);
	if (!m_confirmStore) {
		m_confirmStore = true;
		m_store.setButtonText("CONFIRM STORE " + slotText);
		const auto old = nameOf({false, slot});
		status("This replaces patch " + slotText + (old.isNotEmpty() ? " (" + old + ")" : juce::String()) +
		       " in the unit's memory. Click again to confirm.");
		return;
	}
	m_confirmStore = false;
	m_store.setButtonText("STORE TO UNIT");
	const auto unitName = m_unitName.getText().trim();
	m_proc.fetchPatch([this, slot, slotText, unitName](const Patch &got) {
		Patch p = got;
		if (unitName.isNotEmpty())
			presets::setName(p, unitName);
		m_proc.storePatch(slot, p);
		refresh();
		status("Stored \"" + presets::nameOf(p) + "\" in patch " + slotText + ". Your DAW project saves the unit's memory.");
	});
}

void PresetsPage::resized()
{
	const int gap = 12;
	auto area = getLocalBounds().reduced(14, 12);
	m_boxList = area.removeFromLeft(900);
	area.removeFromLeft(gap);
	m_boxEdit = area.removeFromTop(150);
	area.removeFromTop(gap);
	m_boxUnit = area.removeFromTop(70);
	area.removeFromTop(gap);
	m_boxFiles = area;

	// list: filters and search, then the table
	auto top = m_boxList.reduced(10).removeFromTop(30);
	for (auto *b : {&m_fAll, &m_fUnit, &m_fLib, &m_fFav}) {
		b->setBounds(top.removeFromLeft(b == &m_fFav || b == &m_fLib ? 112 : 74));
		top.removeFromLeft(6);
	}
	m_search.setBounds(top.removeFromRight(230));
	m_table.setBounds(m_boxList.reduced(10).withTrimmedTop(40));
	auto &h = m_table.getHeader();
	h.setColumnWidth(ColName, m_table.getWidth() - 30 - 56 - 110 - 100 - 16);

	// selected preset: names, category, favourite, save / overwrite / apply / delete
	auto e = m_boxEdit.reduced(12).withTrimmedTop(18);
	auto r1 = e.removeFromTop(28);
	m_name.setBounds(r1.removeFromLeft(r1.getWidth() - 110));
	r1.removeFromLeft(8);
	m_unitName.setBounds(r1);
	e.removeFromTop(8);
	auto r2 = e.removeFromTop(28);
	m_category.setBounds(r2.removeFromLeft(r2.getWidth() - 128));
	r2.removeFromLeft(8);
	m_fav.setBounds(r2);
	e.removeFromTop(10);
	auto r3 = e.removeFromTop(32);
	const int bw = (r3.getWidth() - 3 * 8) / 4;
	for (auto *b : {&m_saveNew, &m_overwrite, &m_apply, &m_delete}) {
		b->setBounds(r3.removeFromLeft(bw));
		r3.removeFromLeft(8);
	}

	// unit memory: program and store
	auto u = m_boxUnit.reduced(12, 10).withTrimmedTop(20).withTrimmedLeft(110);
	m_slot.setBounds(u.removeFromLeft(64));
	u.removeFromLeft(8);
	m_store.setBounds(u);

	// files
	auto f = m_boxFiles.reduced(12).withTrimmedTop(18);
	auto f1 = f.removeFromTop(30);
	const int each = (f1.getWidth() - 6) / 2;
	for (auto *b : {&m_import, &m_export}) {
		b->setBounds(f1.removeFromLeft(each));
		f1.removeFromLeft(6);
	}
}

void PresetsPage::paint(juce::Graphics &g)
{
	const std::pair<juce::Rectangle<int>, const char *> boxes[] = {
		{m_boxList, ""}, {m_boxEdit, "SELECTED PRESET"}, {m_boxUnit, "UNIT MEMORY"}, {m_boxFiles, "FILES"}};
	for (const auto &[r, t] : boxes) {
		g.setColour(tl::box);
		g.fillRoundedRectangle(r.toFloat(), 6.0f);
		g.setColour(tl::line);
		g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 6.0f, 1.0f);
		g.setColour(tl::green);
		g.setFont(font(12.0f, true));
		if (*t != 0)
			g.drawText(t, r.withHeight(24).reduced(12, 0), juce::Justification::centredLeft);
	}
	g.setColour(tl::dim);
	g.setFont(font(11.0f));
	g.drawText("Program 00-99", m_boxUnit.withTrimmedLeft(12).withWidth(100).withTrimmedTop(20), juce::Justification::centredLeft);
	g.drawFittedText(m_status, m_boxFiles.reduced(12).withTrimmedTop(60), juce::Justification::topLeft, 3);
}

} // namespace xpander
