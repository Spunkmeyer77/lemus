#include "EditorPanel.h"
#include "EditParams.h"

#include "Matrix1000Panel.h"

namespace matrix1000 {

namespace {
const juce::String kStore = "https://ticcoross.gumroad.com/";
const juce::String kMail = "ticcoross@gmail.com";
const juce::String kSource = "https://github.com/Spunkmeyer77/lemus";
const juce::Rectangle<int> kLogoArea{10, 4, 192, 38}; // the TR icon and the wordmark in the header
constexpr int kCellH = 86, kTitleH = 20, kPad = 6;

juce::Font font(float h, bool bold = false)
{
	return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}

std::unique_ptr<juce::Drawable> svg(const char *data, int size)
{
	return juce::Drawable::createFromImageData(data, size_t(size));
}
} // namespace

// ================================================================== look

EditorLook::EditorLook()
{
	setColour(juce::PopupMenu::backgroundColourId, tl::panel);
	setColour(juce::PopupMenu::textColourId, tl::ink);
	setColour(juce::PopupMenu::highlightedBackgroundColourId, tl::accent);
	setColour(juce::PopupMenu::highlightedTextColourId, tl::ink);
	setColour(juce::ComboBox::textColourId, tl::ink);
	setColour(juce::Slider::textBoxTextColourId, tl::ink);
	setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
	setColour(juce::TextButton::textColourOffId, tl::ink);
	setColour(juce::TextButton::textColourOnId, tl::ink);
}

void EditorLook::drawRotarySlider(juce::Graphics &g, int x, int y, int w, int h, float pos, float start, float end,
                                  juce::Slider &s)
{
	const auto r = juce::Rectangle<float>(float(x), float(y), float(w), float(h)).reduced(3.0f);
	const float d = juce::jmin(r.getWidth(), r.getHeight());
	const auto c = r.getCentre();
	const float rad = d * 0.5f;
	// track and value arc (signed knobs fill from the centre)
	juce::Path track;
	track.addCentredArc(c.x, c.y, rad - 2, rad - 2, 0, start, end, true);
	g.setColour(tl::line);
	g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
	const bool centred = s.getMinimum() < 0;
	const float from = centred ? (start + end) * 0.5f : start;
	const float to = start + pos * (end - start);
	juce::Path arc;
	arc.addCentredArc(c.x, c.y, rad - 2, rad - 2, 0, juce::jmin(from, to), juce::jmax(from, to), true);
	g.setColour(tl::accent);
	g.strokePath(arc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
	// cap
	const float cr = rad - 7;
	g.setGradientFill(juce::ColourGradient(tl::knobTop, c.x, c.y - cr, tl::knob, c.x, c.y + cr, false));
	g.fillEllipse(c.x - cr, c.y - cr, cr * 2, cr * 2);
	g.setColour(juce::Colours::black.withAlpha(0.5f));
	g.drawEllipse(c.x - cr, c.y - cr, cr * 2, cr * 2, 1.0f);
	// pointer
	juce::Path p;
	p.addRoundedRectangle(-1.5f, -cr + 2, 3.0f, cr * 0.55f, 1.5f);
	g.setColour(tl::ink);
	g.fillPath(p, juce::AffineTransform::rotation(to).translated(c.x, c.y));
}

void EditorLook::drawLinearSlider(juce::Graphics &g, int x, int y, int w, int h, float pos, float, float,
                                  juce::Slider::SliderStyle st, juce::Slider &s)
{
	LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0, 0, st, s);
}

void EditorLook::drawComboBox(juce::Graphics &g, int w, int h, bool, int, int, int, int, juce::ComboBox &cb)
{
	const auto r = juce::Rectangle<float>(0, 0, float(w), float(h)).reduced(0.5f);
	g.setColour(tl::knob);
	g.fillRoundedRectangle(r, 4.0f);
	g.setColour(cb.isMouseOver(true) ? tl::accent.withAlpha(0.7f) : tl::line);
	g.drawRoundedRectangle(r, 4.0f, 1.0f);
	juce::Path a;
	const float ax = float(w) - 11, ay = float(h) * 0.5f;
	a.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
	g.setColour(tl::dim);
	g.fillPath(a);
}

juce::Font EditorLook::getComboBoxFont(juce::ComboBox &) { return font(12.5f, true); }

void EditorLook::positionComboBoxText(juce::ComboBox &cb, juce::Label &l)
{
	l.setBounds(4, 0, cb.getWidth() - 20, cb.getHeight());
	l.setFont(getComboBoxFont(cb));
	l.setJustificationType(juce::Justification::centred);
}

void EditorLook::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
	g.fillAll(tl::panel);
	g.setColour(tl::line);
	g.drawRect(0, 0, w, h);
}

void EditorLook::drawButtonBackground(juce::Graphics &g, juce::Button &b, const juce::Colour &, bool over, bool down)
{
	const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
	const bool on = b.getToggleState();
	g.setColour(on ? tl::accent : (down ? tl::knobTop : (over ? tl::knob.brighter(0.15f) : tl::knob)));
	g.fillRoundedRectangle(r, 5.0f);
	g.setColour(on ? tl::accent : tl::line);
	g.drawRoundedRectangle(r, 5.0f, 1.0f);
}

juce::Font EditorLook::getTextButtonFont(juce::TextButton &, int) { return font(12.5f, true); }

// ================================================================== a control

Control::Control(juce::AudioProcessorValueTreeState &s, const juce::String &id, const juce::String &label) : m_label(label)
{
	auto *p = s.getParameter(id);
	if (dynamic_cast<juce::AudioParameterChoice *>(p) != nullptr) {
		m_combo = std::make_unique<juce::ComboBox>();
		m_combo->addItemList(p->getAllValueStrings(), 1);
		addAndMakeVisible(*m_combo);
		m_ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(s, id, *m_combo);
	} else {
		m_slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
		m_slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 16);
		m_slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
		m_slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
		m_slider->setColour(juce::Slider::textBoxTextColourId, tl::ink);
		m_slider->setMouseDragSensitivity(220);
		m_slider->setDoubleClickReturnValue(true, 0.0);
		addAndMakeVisible(*m_slider);
		m_sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, *m_slider);
		if (m_slider->getMinimum() < 0)
			m_slider->textFromValueFunction = [](double v) {
				const int i = juce::roundToInt(v);
				return i > 0 ? "+" + juce::String(i) : juce::String(i);
			};
		m_slider->updateText();
	}
}

void Control::resized()
{
	auto r = getLocalBounds();
	r.removeFromTop(16);
	if (m_slider)
		m_slider->setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth(), 64), r.getHeight()));
	else
		m_combo->setBounds(r.withTrimmedBottom(16).withSizeKeepingCentre(r.getWidth() - 8, 24)); // centred on the knobs' caps
}

void Control::paint(juce::Graphics &g)
{
	g.setColour(tl::dim);
	g.setFont(font(11.0f, true));
	g.drawFittedText(m_label.toUpperCase(), getLocalBounds().removeFromTop(16), juce::Justification::centred, 1, 0.8f);
}

// ================================================================== the panel

EditorPanel::EditorPanel(Matrix1000Processor &p) : m_proc(p)
{
	setLookAndFeel(&m_look);
	m_icon = svg(Matrix1000Panel::tl_icon_white_svg, Matrix1000Panel::tl_icon_white_svgSize);
	m_word = svg(Matrix1000Panel::tl_wordmark_white_svg, Matrix1000Panel::tl_wordmark_white_svgSize);
	build();
	addAndMakeVisible(m_read);
	addAndMakeVisible(m_about);
	m_read.setTooltip("Read the patch in the edit buffer into the knobs");
	m_read.onClick = [this] { m_proc.readPatch(); };
	m_about.onClick = [this] {
		m_showAbout = !m_showAbout;
		for (auto *c : getChildren())
			if (c != &m_about)
				c->setInterceptsMouseClicks(!m_showAbout, !m_showAbout);
		repaint();
	};
	showPage(0);
	startTimerHz(4);
	setRepaintsOnMouseActivity(false);
}

void EditorPanel::mouseMove(const juce::MouseEvent &e)
{
	setMouseCursor(!m_showAbout && kLogoArea.contains(e.getPosition()) ? juce::MouseCursor::PointingHandCursor
	                                                                     : juce::MouseCursor::NormalCursor);
}

EditorPanel::~EditorPanel() { setLookAndFeel(nullptr); }

void EditorPanel::build()
{
	using namespace edit;
	auto section = [this](Page &page, const juce::String &title, int cols, std::initializer_list<const char *> ids) {
		Section s{title, cols, {}, {}};
		for (const char *id : ids) {
			juce::String label;
			for (const auto &p : kParams)
				if (juce::String(p.id) == id) {
					label = p.name;
					// The section says which block: the knob says what.
					for (const char *pre : {"DCO 1 ", "DCO 2 ", "VCF ", "ENV 1 ", "ENV 2 ", "ENV 3 ", "LFO 1 ", "LFO 2 "})
						if (label.startsWith(pre) && title.startsWith(juce::String(pre).trim()))
							label = label.fromFirstOccurrenceOf(pre, false, false);
				}
			s.controls.push_back(std::make_unique<Control>(m_proc.params(), id, label));
			addChildComponent(*s.controls.back());
		}
		page.sections.push_back(std::move(s));
	};

	m_pages.resize(4);
	m_pages[0].name = "DCO / VCF";
	section(m_pages[0], "DCO 1", 4, {"dco1_freq", "dco1_shape", "dco1_pw", "dco1_wave", "dco1_lfo1", "dco1_pwlfo2", "dco1_sync",
	                                  "dco1_levers", "dco1_porta", "dco1_click"});
	section(m_pages[0], "DCO 2", 4, {"dco2_freq", "dco2_detune", "dco2_shape", "dco2_pw", "dco2_wave", "dco2_lfo1", "dco2_pwlfo2",
	                                  "mix", "dco2_levers", "dco2_porta", "dco2_click"});
	section(m_pages[0], "VCF / VCA", 4, {"vcf_freq", "vcf_res", "vcf_env1", "vcf_press", "fm", "fm_env3", "fm_press", "vcf_keys",
	                                      "vca1", "vca1_vel", "vca2_env2", "vcf_levers"});

	m_pages[1].name = "ENVELOPES";
	for (int n = 1; n <= 3; ++n) {
		const auto e = "env" + juce::String(n) + "_";
		std::vector<juce::String> ids;
		for (const char *k : {"delay", "att", "dec", "sus", "rel", "amp", "vel", "trig", "mode", "lfo"})
			ids.push_back(e + k);
		Section s{"ENV " + juce::String(n), 10, {}, {}};
		for (const auto &id : ids) {
			juce::String label;
			for (const auto &p : kParams)
				if (id == p.id)
					label = juce::String(p.name).fromFirstOccurrenceOf("ENV " + juce::String(n) + " ", false, false);
			s.controls.push_back(std::make_unique<Control>(m_proc.params(), id, label));
			addChildComponent(*s.controls.back());
		}
		m_pages[1].sections.push_back(std::move(s));
	}

	m_pages[2].name = "LFO / MISC";
	section(m_pages[2], "LFO 1", 3, {"lfo1_speed", "lfo1_amp", "lfo1_wave", "lfo1_press", "lfo1_ramp1", "lfo1_trig", "lfo1_retrig",
	                                  "lfo1_lag", "lfo1_sample"});
	section(m_pages[2], "LFO 2", 3, {"lfo2_speed", "lfo2_amp", "lfo2_wave", "lfo2_keys", "lfo2_ramp2", "lfo2_trig", "lfo2_retrig",
	                                  "lfo2_lag", "lfo2_sample"});
	section(m_pages[2], "RAMPS / PORTA / KEYS", 5, {"ramp1_rate", "ramp1_trig", "ramp2_rate", "ramp2_trig", "keymode",
	                                                  "porta_rate", "porta_vel", "porta_mode", "legato", "trk_src", "trk1",
	                                                  "trk2", "trk3", "trk4", "trk5"});

	m_pages[3].name = "MATRIX";
	for (int i = 1; i <= kMatrixSlots; ++i) {
		const auto n = juce::String(i);
		Section s{"MOD " + n, 3, {}, {}};
		s.controls.push_back(std::make_unique<Control>(m_proc.params(), "mod" + n + "_src", "Source"));
		s.controls.push_back(std::make_unique<Control>(m_proc.params(), "mod" + n + "_amt", "Amount"));
		s.controls.push_back(std::make_unique<Control>(m_proc.params(), "mod" + n + "_dst", "Destination"));
		for (auto &c : s.controls)
			addChildComponent(*c);
		m_pages[3].sections.push_back(std::move(s));
	}

	for (int i = 0; i < int(m_pages.size()); ++i) {
		m_pages[size_t(i)].tab = std::make_unique<juce::TextButton>(m_pages[size_t(i)].name);
		m_pages[size_t(i)].tab->onClick = [this, i] { showPage(i); };
		addAndMakeVisible(*m_pages[size_t(i)].tab);
	}
}

void EditorPanel::showPage(int i)
{
	m_page = i;
	for (int k = 0; k < int(m_pages.size()); ++k) {
		auto &pg = m_pages[size_t(k)];
		pg.tab->setToggleState(k == i, juce::dontSendNotification);
		for (auto &s : pg.sections)
			for (auto &c : s.controls)
				c->setVisible(k == i);
	}
	resized();
	repaint();
}

void EditorPanel::resized()
{
	// Header: brand left, page tabs centred, READ PATCH and ABOUT right.
	constexpr int tabW = 118, tabH = 28;
	const int tabsW = int(m_pages.size()) * tabW + (int(m_pages.size()) - 1) * 6;
	int x = (kWidth - tabsW) / 2;
	for (auto &pg : m_pages) {
		pg.tab->setBounds(x, (kHeader - tabH) / 2, tabW, tabH);
		x += tabW + 6;
	}
	m_about.setBounds(kWidth - 14 - 84, (kHeader - tabH) / 2, 84, tabH);
	m_read.setBounds(m_about.getX() - 8 - 112, (kHeader - tabH) / 2, 112, tabH);

	// Body: the page's sections left to right, wrapping, centred as a block both ways.
	auto &pg = m_pages[size_t(m_page)];
	const int cellW = m_page == 3 ? 74 : (m_page == 1 ? 108 : 96);
	const int bodyW = kWidth - 2 * 14, gap = 10;
	struct Row {
		std::vector<Section *> s;
		int w = 0, h = 0;
	};
	std::vector<Row> rows(1);
	for (auto &s : pg.sections) {
		const int rowsIn = (int(s.controls.size()) + s.cols - 1) / s.cols;
		const int w = s.cols * cellW + 2 * kPad, h = kTitleH + rowsIn * kCellH + kPad;
		if (!rows.back().s.empty() && rows.back().w + gap + w > bodyW)
			rows.emplace_back();
		auto &r = rows.back();
		r.w += (r.s.empty() ? 0 : gap) + w;
		r.h = juce::jmax(r.h, h);
		r.s.push_back(&s);
	}
	int totalH = 0;
	for (auto &r : rows)
		totalH += r.h;
	totalH += gap * (int(rows.size()) - 1);
	int y = kHeader + (kHeight - kHeader - totalH) / 2;
	for (auto &r : rows) {
		int sx = (kWidth - r.w) / 2;
		for (auto *s : r.s) {
			const int rowsIn = (int(s->controls.size()) + s->cols - 1) / s->cols;
			const int w = s->cols * cellW + 2 * kPad;
			s->area = {sx, y, w, r.h};
			// controls centred in their box
			const int gridH = rowsIn * kCellH;
			const int gy = y + kTitleH + (r.h - kTitleH - kPad - gridH) / 2;
			for (int i = 0; i < int(s->controls.size()); ++i) {
				const int row = i / s->cols, col = i % s->cols;
				const int inRow = juce::jmin(s->cols, int(s->controls.size()) - row * s->cols);
				const int rx = sx + kPad + (s->cols - inRow) * cellW / 2; // a short last row centred
				s->controls[size_t(i)]->setBounds(rx + col * cellW, gy + row * kCellH, cellW, kCellH);
			}
			sx += w + gap;
		}
		y += r.h + gap;
	}
}

void EditorPanel::paint(juce::Graphics &g)
{
	g.fillAll(tl::bg);
	// header
	auto head = getLocalBounds().removeFromTop(kHeader);
	g.setColour(tl::panel);
	g.fillRect(head);
	g.setColour(tl::line);
	g.drawHorizontalLine(0, 0, float(kWidth));
	g.drawHorizontalLine(kHeader - 1, 0, float(kWidth));
	if (m_icon)
		m_icon->drawWithin(g, juce::Rectangle<float>(14, 8, 26, 30), juce::RectanglePlacement::centred, 1.0f);
	if (m_word)
		m_word->drawWithin(g, juce::Rectangle<float>(48, 15, 150, 16), juce::RectanglePlacement::xLeft, 1.0f);
	g.setColour(tl::ink);
	g.setFont(font(14.0f, true));
	g.drawText("UNIT 1000", 212, 0, 150, kHeader, juce::Justification::centredLeft);
	g.setColour(tl::dim);
	g.setFont(font(12.0f));
	g.drawText("v" MATRIX_EDITOR_VERSION, 330, 0, 60, kHeader, juce::Justification::centredLeft);

	// sections
	for (auto &s : m_pages[size_t(m_page)].sections) {
		const auto a = s.area.toFloat();
		g.setColour(tl::box);
		g.fillRoundedRectangle(a, 6.0f);
		g.setColour(tl::line);
		g.drawRoundedRectangle(a.reduced(0.5f), 6.0f, 1.0f);
		g.setColour(tl::accent);
		g.setFont(font(12.0f, true));
		g.drawText(s.title, s.area.withHeight(kTitleH).reduced(10, 0), juce::Justification::centredLeft);
	}
}

void EditorPanel::paintOverChildren(juce::Graphics &g)
{
	// Status while the knobs don't yet show the patch.
	if (!m_proc.patchKnown() && !m_showAbout) {
		g.setColour(tl::dim);
		g.setFont(font(11.0f));
		g.drawText("reading patch...", m_read.getX() - 130, 0, 120, kHeader, juce::Justification::centredRight);
	}
	if (!m_showAbout)
		return;
	g.setColour(juce::Colours::black.withAlpha(0.72f));
	g.fillRect(getLocalBounds().withTrimmedTop(kHeader));
	m_aboutBox = juce::Rectangle<int>(0, 0, 540, 270).withCentre({kWidth / 2, kHeader + (kHeight - kHeader) / 2});
	const auto b = m_aboutBox.toFloat();
	g.setGradientFill(juce::ColourGradient(tl::panel.brighter(0.08f), b.getX(), b.getY(), tl::bg, b.getX(), b.getBottom(), false));
	g.fillRoundedRectangle(b, 10.0f);
	g.setColour(tl::accent);
	g.drawRoundedRectangle(b.reduced(0.5f), 10.0f, 1.5f);
	auto r = m_aboutBox.reduced(26, 20);
	auto top = r.removeFromTop(64);
	if (m_icon)
		m_icon->drawWithin(g, top.removeFromLeft(56).toFloat(), juce::RectanglePlacement::centred, 1.0f);
	top.removeFromLeft(14);
	if (m_word)
		m_word->drawWithin(g, top.removeFromTop(30).toFloat().withTrimmedTop(6), juce::RectanglePlacement::xLeft, 1.0f);
	g.setColour(tl::ink);
	g.setFont(font(20.0f, true));
	g.drawText("UNIT 1000  v" MATRIX_EDITOR_VERSION, top, juce::Justification::centredLeft);
	r.removeFromTop(10);
	g.setColour(tl::dim);
	g.setFont(font(13.0f));
	g.drawFittedText("Full parameter editor for the Oberheim Matrix-1000 emulation.\n"
	                 "Sound engine: Lemus ob-poly-1000 by lemus-dev (AGPL-3.0), real OS 1.11 firmware.\n"
	                 "Not affiliated with Oberheim.",
	                 r.removeFromTop(58), juce::Justification::topLeft, 4);
	r.removeFromTop(6);
	auto link = [&](juce::Rectangle<int> &box, const juce::String &label, const juce::String &text) {
		auto row = r.removeFromTop(24);
		g.setColour(tl::dim);
		g.drawText(label, row.removeFromLeft(80), juce::Justification::centredLeft);
		g.setColour(tl::accent);
		g.drawText(text, row, juce::Justification::centredLeft);
		box = row.withWidth(juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), text) + 4);
	};
	link(m_linkStore, "Store", kStore);
	link(m_linkMail, "Contact", kMail);
	link(m_linkSource, "Source", kSource);
	g.setColour(tl::dim.withAlpha(0.7f));
	g.setFont(font(11.0f));
	g.drawText("click anywhere to close", m_aboutBox.withTrimmedBottom(10), juce::Justification::centredBottom);
}

void EditorPanel::mouseDown(const juce::MouseEvent &e)
{
	if (!m_showAbout) {
		if (kLogoArea.contains(e.getPosition()))
			juce::URL(kStore).launchInDefaultBrowser(); // the Transistor Labs logo: the store
		return;
	}
	const auto p = e.getPosition();
	if (m_linkStore.contains(p))
		juce::URL(kStore).launchInDefaultBrowser();
	else if (m_linkMail.contains(p))
		juce::URL("mailto:" + kMail).launchInDefaultBrowser();
	else if (m_linkSource.contains(p))
		juce::URL(kSource).launchInDefaultBrowser();
	m_about.onClick();
}

void EditorPanel::timerCallback()
{
	const bool known = m_proc.patchKnown();
	if (known != m_lastKnown) {
		m_lastKnown = known;
		repaint();
	}
}

} // namespace matrix1000
