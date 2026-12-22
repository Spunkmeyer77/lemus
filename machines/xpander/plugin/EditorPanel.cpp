#include "EditorPanel.h"

#include "XpanderPanel.h"

namespace xpander {

namespace {
const juce::String kStore = "https://ticcoross.gumroad.com/";
const juce::String kMail = "ticcoross@gmail.com";
const juce::String kSource = "https://github.com/Spunkmeyer77/lemus";
const juce::Rectangle<int> kLogo{10, 4, 192, 38};
const juce::Rectangle<int> kName{1148, 9, 246, 28}; // the patch display, between its arrows
constexpr int kRandom = 5, kPresets = 6;
constexpr int kTitle = 20;

juce::Font font(float h, bool bold = true) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }

std::unique_ptr<juce::Drawable> svg(const char *data, int size) { return juce::Drawable::createFromImageData(data, size_t(size)); }
} // namespace

// ================================================================== look

EditorLook::EditorLook()
{
	setColour(juce::PopupMenu::backgroundColourId, tl::head);
	setColour(juce::PopupMenu::textColourId, tl::ink);
	setColour(juce::PopupMenu::highlightedBackgroundColourId, tl::bar);
	setColour(juce::PopupMenu::highlightedTextColourId, tl::ink);
	setColour(juce::ComboBox::textColourId, tl::ink);
	setColour(juce::Slider::textBoxTextColourId, tl::ink);
	setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
	setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
	setColour(juce::TextButton::textColourOffId, tl::ink);
	setColour(juce::TextButton::textColourOnId, tl::ink);
}

void EditorLook::drawRotarySlider(juce::Graphics &g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider &s)
{
	const auto c = juce::Rectangle<int>(x, y, w, h).toFloat().getCentre();
	const float rad = float(juce::jmin(w, h)) * 0.5f - 2.0f;
	// VOICE PAN: LEFT to RIGHT over the whole turn, MID straight up; DIR, which is no place, straight down.
	const bool pan = s.getProperties()["pan"], direct = pan && pos > 0.99f;
	const float now = direct ? juce::MathConstants<float>::pi : start + pos * (pan ? 7.0f / 6.0f : 1.0f) * (end - start);
	const float from = pan || s.getMinimum() < 0 ? (start + end) * 0.5f : start;
	auto arc = [&](float a, float b, juce::Colour col) {
		juce::Path p;
		p.addCentredArc(c.x, c.y, rad - 1, rad - 1, 0, juce::jmin(a, b), juce::jmax(a, b), true);
		g.setColour(col);
		g.strokePath(p, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
	};
	arc(start, end, tl::line);
	if (!direct)
		arc(from, now, tl::green);
	const float r = rad - 5;
	g.setGradientFill(juce::ColourGradient(juce::Colour(0xff3c3d40), c.x, c.y - r, juce::Colour(0xff151517), c.x, c.y + r, false));
	g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
	g.setColour(juce::Colours::black.withAlpha(0.6f));
	g.drawEllipse(c.x - r, c.y - r, 2 * r, 2 * r, 1.0f);
	juce::Path p;
	p.addRoundedRectangle(-1.25f, -r + 1.5f, 2.5f, r * 0.6f, 1.2f);
	g.setColour(tl::ink);
	g.fillPath(p, juce::AffineTransform::rotation(now).translated(c.x, c.y));
}

void EditorLook::drawComboBox(juce::Graphics &g, int w, int h, bool, int, int, int, int, juce::ComboBox &cb)
{
	const auto r = juce::Rectangle<int>(w, h).toFloat().reduced(0.5f);
	g.setColour(tl::cap);
	g.fillRoundedRectangle(r, 3.0f);
	g.setColour(cb.isMouseOver(true) ? tl::cyan : tl::line);
	g.drawRoundedRectangle(r, 3.0f, 1.0f);
	juce::Path a;
	const float ax = float(w) - 10, ay = float(h) * 0.5f;
	a.addTriangle(ax - 3.5f, ay - 2, ax + 3.5f, ay - 2, ax, ay + 2.5f);
	g.setColour(tl::dim);
	g.fillPath(a);
}

juce::Font EditorLook::getComboBoxFont(juce::ComboBox &) { return font(12.0f); }

void EditorLook::positionComboBoxText(juce::ComboBox &cb, juce::Label &l)
{
	l.setBounds(3, 0, cb.getWidth() - 18, cb.getHeight());
	l.setFont(getComboBoxFont(cb));
	l.setJustificationType(juce::Justification::centred);
}

void EditorLook::drawPopupMenuBackground(juce::Graphics &g, int w, int h)
{
	g.fillAll(tl::head);
	g.setColour(tl::bar);
	g.drawRect(0, 0, w, h);
}

void EditorLook::drawButtonBackground(juce::Graphics &g, juce::Button &b, const juce::Colour &, bool over, bool down)
{
	const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
	if (b.getProperties()["primary"]) {
		g.setColour(down ? tl::bar.darker(0.2f) : (over ? tl::bar.brighter(0.15f) : tl::bar));
		g.fillRoundedRectangle(r, 4.0f);
		return;
	}
	const bool on = b.getToggleState(), lamp = b.getProperties()["lamp"];
	g.setColour(on && !lamp ? tl::bar : (down ? juce::Colours::black : (over ? tl::cap.brighter(0.15f) : tl::cap)));
	g.fillRoundedRectangle(r, 3.0f);
	g.setColour(on ? (lamp ? tl::red.withAlpha(0.55f) : tl::bar) : tl::line);
	g.drawRoundedRectangle(r, 3.0f, 1.0f);
	if (lamp) { // a switch: its LED at the left, as the panel's
		const auto led = juce::Rectangle<float>(6, 6).withCentre({9.0f, r.getCentreY()});
		if (on) {
			g.setColour(tl::red.withAlpha(0.3f));
			g.fillEllipse(led.expanded(2.5f));
		}
		g.setColour(on ? tl::red : juce::Colour(0xff5a3434));
		g.fillEllipse(led);
	}
}

void EditorLook::drawButtonText(juce::Graphics &g, juce::TextButton &b, bool, bool)
{
	const bool lamp = b.getProperties()["lamp"];
	g.setFont(getTextButtonFont(b, b.getHeight()));
	g.setColour(lamp && !b.getToggleState() ? tl::dim : tl::ink);
	g.drawFittedText(b.getButtonText(), b.getLocalBounds().withTrimmedLeft(lamp ? 14 : 2).withTrimmedRight(2), juce::Justification::centred, 1, 0.75f);
}

juce::Font EditorLook::getTextButtonFont(juce::TextButton &b, int) { return font(b.getProperties()["lamp"] ? 11.0f : b.getProperties()["big"] ? 17.0f : 12.5f); }

// ================================================================== a control

Control::Control(XpanderProcessor &proc, const juce::String &id, const juce::String &label) : m_proc(proc), m_id(id), m_label(label)
{
	auto &s = proc.params();
	auto *p = s.getParameter(id);
	jassert(p != nullptr);
	const bool pan = id.startsWith("pan");
	if (!pan && dynamic_cast<juce::AudioParameterChoice *>(p) != nullptr) {
		m_combo = std::make_unique<juce::ComboBox>();
		m_combo->addItemList(p->getAllValueStrings(), 1);
		m_ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(s, id, *m_combo);
		addAndMakeVisible(*m_combo);
	} else if (dynamic_cast<juce::AudioParameterBool *>(p) != nullptr) {
		m_switch = std::make_unique<juce::TextButton>(label);
		m_switch->getProperties().set("lamp", true);
		m_switch->setClickingTogglesState(true);
		m_ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(s, id, *m_switch);
		addAndMakeVisible(*m_switch);
	} else {
		m_slider = std::make_unique<juce::Slider>(juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
		m_slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 44, 14);
		m_slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
		m_slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
		m_slider->setColour(juce::Slider::textBoxTextColourId, tl::ink);
		m_slider->setMouseDragSensitivity(220);
		m_slider->setPopupMenuEnabled(false);
		m_slider->setDoubleClickReturnValue(true, 0.0);
		m_sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(s, id, *m_slider);
		if (m_slider->getMinimum() < 0)
			m_slider->textFromValueFunction = [](double v) { return (juce::roundToInt(v) > 0 ? "+" : "") + juce::String(juce::roundToInt(v)); };
		if (pan) {
			m_slider->getProperties().set("pan", true);
			m_slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 14);
			m_slider->setDoubleClickReturnValue(true, edit::kPanMid);
		}
		m_slider->updateText();
		addAndMakeVisible(*m_slider);
	}
	addMouseListener(this, true);
	refresh();
}

void Control::resized()
{
	auto r = getLocalBounds();
	if (m_switch) {
		m_switch->setBounds(r);
		return;
	}
	if (m_label.isNotEmpty())
		r.removeFromTop(14);
	if (m_slider)
		m_slider->setBounds(r);
	else // centred on the knobs' caps beside it
		m_combo->setBounds(m_label.isEmpty() ? r : r.withTrimmedBottom(14).withSizeKeepingCentre(r.getWidth() - 4, 24));
}

void Control::paint(juce::Graphics &g)
{
	if (m_switch || m_label.isEmpty())
		return;
	const bool marked = m_mark.isNotEmpty();
	g.setColour(marked ? tl::green : tl::cyan);
	g.setFont(font(10.5f));
	g.drawFittedText(marked ? m_mark : m_label, getLocalBounds().removeFromTop(14), juce::Justification::centred, 1, 0.75f);
}

void Control::refresh()
{
	const int cc = m_proc.ccOf(m_id);
	const bool learning = m_proc.learning() == m_id;
	const juce::String mark = learning ? juce::String("MOVE A CC") : cc >= 0 ? (m_label.isEmpty() ? "" : m_label + " ") + "CC" + juce::String(cc) : juce::String();
	if (mark == m_mark)
		return;
	m_mark = mark;
	if (m_switch)
		m_switch->setButtonText(mark.isNotEmpty() ? mark : m_label);
	repaint();
}

void Control::mouseDown(const juce::MouseEvent &e)
{
	if (e.mods.isPopupMenu())
		menu();
}

void Control::menu()
{
	juce::PopupMenu m;
	m.setLookAndFeel(&getLookAndFeel());
	const int cc = m_proc.ccOf(m_id);
	const bool learning = m_proc.learning() == m_id;
	m.addSectionHeader(m_proc.params().getParameter(m_id)->getName(40));
	m.addItem(1, learning ? "Stop learning" : "MIDI learn: move a controller");
	m.addItem(2, cc >= 0 ? "Forget CC " + juce::String(cc) : juce::String("No controller"), cc >= 0);
	m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this), [safe = juce::Component::SafePointer<Control>(this), learning](int r) {
		if (safe == nullptr || r == 0)
			return;
		if (r == 1)
			safe->m_proc.learn(learning ? juce::String() : safe->m_id);
		else
			safe->m_proc.setCc(safe->m_id, -1);
	});
}

// ================================================================== the panel

EditorPanel::EditorPanel(XpanderProcessor &p) : m_proc(p)
{
	setLookAndFeel(&m_look);
	m_icon = svg(XpanderPanel::tl_icon_white_svg, XpanderPanel::tl_icon_white_svgSize);
	m_word = svg(XpanderPanel::tl_wordmark_white_svg, XpanderPanel::tl_wordmark_white_svgSize);
	setSize(kWidth, kHeight);
	build();
	m_prev.setBounds(kName.getX() - 32, 9, 28, 28);
	m_next.setBounds(kName.getRight() + 4, 9, 28, 28);
	m_prev.setTooltip("Previous preset");
	m_next.setTooltip("Next preset");
	m_prev.onClick = [this] { m_presets->step(-1); };
	m_next.onClick = [this] { m_presets->step(1); };
	addAndMakeVisible(m_prev);
	addAndMakeVisible(m_next);
	m_proc.onPresetChanged = [this] {
		if (m_presets->isVisible())
			m_presets->refresh();
	};
	m_about.setBounds(kWidth - 12 - 70, 9, 70, 28);
	m_about.onClick = [this] {
		m_showAbout = !m_showAbout;
		for (auto *c : getChildren())
			if (c != &m_about)
				c->setInterceptsMouseClicks(!m_showAbout, !m_showAbout);
		repaint();
	};
	addAndMakeVisible(m_about);
	showPage(0);
	startTimerHz(8);
}

EditorPanel::~EditorPanel()
{
	m_proc.onPresetChanged = nullptr;
	setLookAndFeel(nullptr);
}

Control *EditorPanel::add(int page, const juce::String &id, juce::Rectangle<int> r, const juce::String &label)
{
	juce::String text = label;
	if (label.isEmpty())
		for (const auto &p : edit::params())
			if (id == juce::StringRef(p.id.c_str())) {
				text = p.name;
				for (const char *pre : {"VCO 1 ", "VCO 2 ", "VCF ", "GLIDE "})
					if ((p.mask != 0 || *pre == 'V') && text.startsWith(pre)) {
						text = text.fromFirstOccurrenceOf(pre, false, false);
						break;
					}
				for (const char *pre : {"LFO ", "ENV ", "TRACK ", "RAMP "}) // and its number
					if (page != 0 && text.startsWith(pre))
						text = text.substring(int(std::strlen(pre)) + 2);
			}
	auto c = std::make_unique<Control>(m_proc, id, text == "-" ? juce::String() : text);
	c->setBounds(r);
	addChildComponent(*c);
	m_controls.emplace_back(page, std::move(c));
	return m_controls.back().second.get();
}

void EditorPanel::build()
{
	const char *names[] = {"VCO / VCF", "ENVELOPES", "LFOS", "RAMP / TRACK", "MATRIX", "RANDOM", "PRESETS"};
	for (int i = 0; i < 7; ++i) {
		auto t = std::make_unique<juce::TextButton>(names[i]);
		t->setBounds(368 + i * 104, 9, 99, 28);
		t->onClick = [this, i] { showPage(i); };
		addAndMakeVisible(*t);
		m_tabs.push_back(std::move(t));
	}
	buildRandom();
	m_presets = std::make_unique<PresetsPage>(m_proc);
	m_presets->setBounds(0, kHeader, kWidth, kHeight - kHeader);
	addChildComponent(*m_presets);
	const int bodyH = kHeight - kHeader;
	using Ids = std::vector<const char *>;

	// VCO / VCF: knobs in two rows, the switches under them, a row for each kind.
	{
		struct S {
			const char *title, *pre;
			Ids knobs;
			std::vector<std::pair<const char *, Ids>> switches;
		};
		const Ids mods{"keyb", "lag", "lev1", "vib"};
		const S list[] = {
			{"VCO 1", "vco1_", {"freq", "detune", "pw", "vol"}, {{"WAVE", {"tri", "saw", "pulse"}}, {"MOD", mods}}},
			{"VCO 2", "vco2_", {"freq", "detune", "pw", "vol"}, {{"WAVE", {"tri", "saw", "pulse", "noise"}}, {"MOD", mods}, {"SYNC", {"sync"}}}},
			{"VCF / VCA", "vcf_", {"freq", "res", "mode", "vca1", "vca2"}, {{"MOD", mods}}},
			{"FM / GLIDE", "", {"fm_amp", "fm_dest", "lag_in", "lag_rate"}, {{"GLIDE", {"lag_legato", "lag_expo", "lag_equal"}}}}};
		constexpr int cw = 106, ch = 116, pad = 10, gap = 12, sh = 24, sg = 5;
		constexpr int panW = 164;
		int total = 4 * gap + panW;
		for (const auto &s : list)
			total += (s.knobs.size() > 4 ? 3 : 2) * cw + 2 * pad + (s.knobs.size() > 4 ? 0 : 60);
		int x = (kWidth - total) / 2;
		const int h = kTitle + 2 * ch + 3 * (sh + sg) + 14, y = kHeader + (bodyH - h) / 2;
		for (const auto &s : list) {
			const int cols = s.knobs.size() > 4 ? 3 : 2, w = cols * cw + 2 * pad + (cols == 2 ? 60 : 0);
			m_boxes.push_back({0, s.title, {x, y, w, h}});
			const int n = int(s.knobs.size());
			for (int i = 0; i < n; ++i) {
				const int row = i / cols, in = juce::jmin(cols, n - row * cols);
				const int cell = (w - 2 * pad) / in;
				add(0, juce::String(s.pre) + s.knobs[size_t(i)], {x + pad + (i % cols) * cell + (cell - 92) / 2, y + kTitle + 4 + row * ch, 92, ch - 6});
			}
			// the switches, a block centred in what is left
			const int rows = int(s.switches.size()), top = y + kTitle + 2 * ch + 4;
			int sy = top + (y + h - 6 - top - rows * sh - (rows - 1) * sg) / 2;
			for (const auto &[kind, ids] : s.switches) {
				const int k = int(ids.size()), cell = juce::jmin(110, (w - 2 * pad - (k - 1) * sg) / k);
				int sx = x + (w - k * cell - (k - 1) * sg) / 2;
				for (const char *id : ids) {
					add(0, juce::String(s.pre) + id, {sx, sy, cell, sh});
					sx += cell + sg;
				}
				sy += sh + sg;
			}
			x += w + gap;
		}
		// VOICE PAN: the unit's own, whatever the patch
		m_boxes.push_back({0, "VOICE PAN", {x, y, panW, h}});
		constexpr int pw = 70, ph = 77;
		for (int v = 0; v < edit::kVoices; ++v)
			add(0, "pan" + juce::String(v + 1), {x + (panW - 2 * pw) / 2 + (v % 2) * pw, y + kTitle + 3 + (v / 2) * ph, pw, ph - 5}, "VOICE " + juce::String(v + 1));
		const std::pair<const char *, std::array<int, 6>> sets[] = {
			{"SPREAD", {0, 1, 2, 4, 5, 6}}, {"CENTRE", {3, 3, 3, 3, 3, 3}}, {"ALTERNATE L / R", {0, 6, 0, 6, 0, 6}}};
		int sy = y + kTitle + 2 * ch + 4 + (h - 6 - kTitle - 2 * ch - 4 - 3 * sh - 2 * sg) / 2;
		for (const auto &[name, places] : sets) {
			auto b = std::make_unique<juce::TextButton>(name);
			b->setBounds(x + 12, sy, panW - 24, sh);
			b->onClick = [this, places = places] {
				for (int v = 0; v < edit::kVoices; ++v)
					if (auto *q = m_proc.params().getParameter("pan" + juce::String(v + 1))) {
						q->beginChangeGesture();
						q->setValueNotifyingHost(q->convertTo0to1(float(places[size_t(v)])));
						q->endChangeGesture();
					}
			};
			addChildComponent(*b);
			m_panButtons.push_back(std::move(b));
			sy += sh + sg;
		}
	}
	// A section on one line: its title at the left, knobs, selectors, switches.
	struct Item {
		const char *id;
		int w;
	};
	constexpr int titleW = 64;
	auto strip = [&](int page, const juce::String &title, const juce::String &pre, const std::vector<Item> &items, int x, int y, int h) {
		int w = titleW + 10;
		for (const auto &i : items)
			w += i.w + 6;
		m_boxes.push_back({page, title, {x, y, w, h}});
		int cx = x + titleW + 5;
		for (const auto &i : items) {
			const bool sw = dynamic_cast<juce::AudioParameterBool *>(m_proc.params().getParameter(pre + i.id)) != nullptr;
			// a switch sits level with the knobs' caps
			add(page, pre + i.id, sw ? juce::Rectangle<int>(cx, y + 14 + (h - 28 - 24) / 2, i.w, 24) : juce::Rectangle<int>(cx, y + 2, i.w, h - 4));
			cx += i.w + 6;
		}
		return w;
	};
	auto stripWidth = [&](const std::vector<Item> &items) {
		int w = titleW + 10;
		for (const auto &i : items)
			w += i.w + 6;
		return w;
	};
	const std::vector<Item> env{{"delay", 66}, {"att", 66}, {"dec", 66}, {"sus", 66}, {"rel", 66}, {"amp", 66}, {"multi", 78}, {"reset", 78},
	                            {"free", 84}, {"dadr", 96}, {"gated", 78}, {"ext", 84}, {"lfo", 88}, {"lfosrc", 92}};
	const std::vector<Item> lfo{{"speed", 74}, {"amp", 74}, {"wave", 116}, {"sample", 112}, {"retrig", 108}, {"point", 84}, {"lag", 80}};
	const std::vector<Item> trk{{"in", 96}, {"p1", 70}, {"p2", 70}, {"p3", 70}, {"p4", 70}, {"p5", 70}};
	const std::vector<Item> rmp{{"rate", 74}, {"multi", 80}, {"gated", 80}, {"ext", 84}, {"lfo", 88}, {"lfosrc", 96}};
	auto stack = [&](int page, const char *title, const char *pre, const std::vector<Item> &items, int n, int x) {
		constexpr int h = 74, gap = 6;
		const int y = kHeader + (bodyH - n * h - (n - 1) * gap) / 2;
		for (int i = 0; i < n; ++i)
			strip(page, title + juce::String(" ") + juce::String(i + 1), pre + juce::String(i + 1) + "_", items, x, y + i * (h + gap), h);
	};
	stack(1, "ENV", "env", env, 5, (kWidth - stripWidth(env)) / 2);
	stack(2, "LFO", "lfo", lfo, 5, (kWidth - stripWidth(lfo)) / 2);
	const int both = stripWidth(rmp) + 16 + stripWidth(trk), x0 = (kWidth - both) / 2;
	stack(3, "RAMP", "rmp", rmp, 4, x0);
	stack(3, "TRACK", "trk", trk, 3, x0 + stripWidth(rmp) + 16);

	// MATRIX: 20 rows, five columns of four.
	constexpr int mw = 286, mh = 92, mg = 8;
	const int mx = (kWidth - 5 * mw - 4 * mg) / 2, my = kHeader + (bodyH - 4 * mh - 3 * mg) / 2;
	for (int i = 0; i < edit::kRows; ++i) {
		const juce::Rectangle<int> r{mx + (i / 4) * (mw + mg), my + (i % 4) * (mh + mg), mw, mh};
		const auto n = "mod" + juce::String(i + 1);
		m_boxes.push_back({4, juce::String(i + 1), r, i});
		add(4, n + "_src", {r.getX() + 34, r.getY() + 16, 116, 26}, "-");
		add(4, n + "_dst", {r.getX() + 34, r.getY() + 50, 116, 26}, "-");
		add(4, n + "_amt", {r.getX() + 152, r.getY() + 6, 70, mh - 12}, "AMOUNT");
		add(4, n + "_qnt", {r.getX() + 224, r.getY() + 34, 56, 24}, "STEPS");
	}
}

void EditorPanel::buildRandom()
{
	using P = XpanderProcessor;
	// Three boxes side by side, centred: what to roll, how much, roll.
	constexpr int bh = 250, gap = 14, bw = 150, w1 = 4 * bw + 5 * 10, w2 = 200, w3 = 280;
	const int x = (kWidth - (w1 + w2 + w3 + 2 * gap)) / 2, y = kHeader + (kHeight - kHeader - bh) / 2;
	const juce::Rectangle<int> a{x, y, w1, bh}, b{x + w1 + gap, y, w2, bh}, c{x + w1 + w2 + 2 * gap, y, w3, bh};
	m_boxes.push_back({kRandom, "WHAT TO RANDOMIZE", a});
	m_boxes.push_back({kRandom, "AMOUNT", b});
	m_boxes.push_back({kRandom, "ROLL", c});
	const std::pair<const char *, int> secs[] = {{"VCO 1", P::RVco1}, {"VCO 2", P::RVco2}, {"VCF / VCA", P::RVcf}, {"FM / GLIDE", P::RFmLag},
	                                             {"ENVELOPES", P::REnv}, {"LFOS", P::RLfo}, {"RAMP / TRACK", P::RRamp}, {"MATRIX", P::RMatrix}};
	int i = 0;
	for (const auto &[name, bit] : secs) {
		auto t = std::make_unique<juce::TextButton>(name);
		t->setClickingTogglesState(true);
		t->getProperties().set("lamp", true);
		t->setToggleState((m_proc.randomSections & bit) != 0, juce::dontSendNotification);
		t->onClick = [this, raw = t.get(), bit = bit] {
			m_proc.randomSections = raw->getToggleState() ? (m_proc.randomSections | bit) : (m_proc.randomSections & ~bit);
		};
		t->setBounds(a.getX() + 10 + (i % 4) * (bw + 10), y + 48 + (i / 4) * 52, bw, 38);
		addChildComponent(*t);
		m_rSections.push_back(std::move(t));
		++i;
	}
	m_rPlayable.setClickingTogglesState(true);
	m_rPlayable.getProperties().set("lamp", true);
	m_rPlayable.setToggleState(m_proc.randomPlayable, juce::dontSendNotification);
	m_rPlayable.onClick = [this] { m_proc.randomPlayable = m_rPlayable.getToggleState(); };
	m_rPlayable.setBounds(a.getCentreX() - 110, y + 176, 220, 36);
	m_rAmount.setRange(0, 100, 1);
	m_rAmount.setValue(m_proc.randomAmount * 100.0, juce::dontSendNotification);
	m_rAmount.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 20);
	m_rAmount.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
	m_rAmount.setColour(juce::Slider::textBoxTextColourId, tl::ink);
	m_rAmount.setTextValueSuffix(" %");
	m_rAmount.setDoubleClickReturnValue(true, 50.0);
	m_rAmount.onValueChange = [this] { m_proc.randomAmount = float(m_rAmount.getValue() / 100.0); };
	m_rAmount.setBounds(b.withTrimmedTop(66).reduced(30, 10));
	m_rRoll.getProperties().set("primary", true);
	m_rRoll.getProperties().set("big", true);
	m_rRoll.setBounds(c.getX() + 30, y + 48, w3 - 60, 70);
	m_rUndo.setBounds(c.getX() + 30, y + 134, w3 - 60, 40);
	m_rRoll.onClick = [this] { m_proc.randomize(m_proc.randomSections, m_proc.randomAmount, m_proc.randomPlayable), m_rUndo.setEnabled(m_proc.canUndoRandom()); };
	m_rUndo.onClick = [this] { m_proc.undoRandom(), m_rUndo.setEnabled(false); };
	m_rUndo.setEnabled(m_proc.canUndoRandom());
	for (juce::Component *k : std::initializer_list<juce::Component *>{&m_rPlayable, &m_rAmount, &m_rRoll, &m_rUndo})
		addChildComponent(*k);
}

void EditorPanel::showPage(int page)
{
	m_page = page;
	for (int i = 0; i < int(m_tabs.size()); ++i)
		m_tabs[size_t(i)]->setToggleState(i == page, juce::dontSendNotification);
	for (auto &[p, c] : m_controls)
		c->setVisible(p == page);
	for (auto &b : m_panButtons)
		b->setVisible(page == 0);
	for (auto &b : m_rSections)
		b->setVisible(page == kRandom);
	for (juce::Component *k : std::initializer_list<juce::Component *>{&m_rPlayable, &m_rAmount, &m_rRoll, &m_rUndo})
		k->setVisible(page == kRandom);
	m_presets->setVisible(page == kPresets);
	repaint();
}

void EditorPanel::paint(juce::Graphics &g)
{
	g.fillAll(tl::bg);
	g.setColour(tl::head);
	g.fillRect(0, 0, kWidth, kHeader);
	g.setColour(tl::bar);
	g.fillRect(0, kHeader - 2, kWidth, 2);
	if (m_icon)
		m_icon->drawWithin(g, {14, 8, 26, 30}, juce::RectanglePlacement::centred, 1.0f);
	if (m_word)
		m_word->drawWithin(g, {48, 15, 150, 16}, juce::RectanglePlacement::xLeft, 1.0f);
	g.setColour(tl::ink);
	g.setFont(font(15.0f));
	g.drawText("UNIT XP", 222, 0, 70, kHeader, juce::Justification::centredLeft);
	g.setColour(tl::dim);
	g.setFont(font(12.0f, false));
	g.drawText("v" UNIT_XP_VERSION, 292, 0, 60, kHeader, juce::Justification::centredLeft);
	// the patch's name, as on the unit's own display
	g.setColour(tl::vfd);
	g.fillRoundedRectangle(kName.toFloat(), 3.0f);
	const bool learning = m_proc.learning().isNotEmpty();
	const bool known = m_proc.patchKnown() && !m_proc.multiMode();
	g.setColour(tl::vfdLit.withAlpha(known || learning ? 1.0f : 0.5f));
	g.setFont(font(13.5f));
	g.drawFittedText(learning ? juce::String("MIDI LEARN: MOVE A CONTROLLER") : known ? m_proc.patchName() : juce::String(m_proc.multiMode() ? "MULTI MODE: PRESS SINGLE TO EDIT" : m_proc.romsLoaded() ? "READING PATCH" : "ROMS MISSING"),
	                 kName.reduced(8, 0), juce::Justification::centred, 1, 0.8f);

	for (const auto &b : m_boxes) {
		if (b.page != m_page)
			continue;
		const auto r = b.area.toFloat();
		g.setColour(tl::box);
		g.fillRoundedRectangle(r, 4.0f);
		g.setFont(font(12.5f));
		if (b.page == 0 || b.page == kRandom) {
			g.setColour(tl::bar);
			g.fillRoundedRectangle(r.withHeight(kTitle), 4.0f);
			g.fillRect(r.withHeight(kTitle).withTrimmedTop(6));
			g.setColour(tl::ink);
			g.drawText(b.title, b.area.withHeight(kTitle), juce::Justification::centred);
		} else {
			const bool refused = b.row >= 0 && m_proc.rowRefused(b.row);
			const auto t = b.area.withWidth(b.row >= 0 ? 28 : 58);
			g.setColour(refused ? tl::red.withAlpha(0.7f) : tl::bar);
			g.fillRoundedRectangle(t.toFloat(), 4.0f);
			g.fillRect(t.toFloat().withTrimmedLeft(6));
			g.setColour(tl::ink);
			g.drawText(b.title, t, juce::Justification::centred);
			if (refused) {
				g.setFont(font(9.5f));
				g.drawText("THIS DESTINATION HAS ITS SIX SOURCES", b.area.withTrimmedLeft(34).withTrimmedTop(b.area.getHeight() - 14), juce::Justification::centredLeft);
			}
		}
	}
	if (m_page == 3) {
		// What the two are for, over their stacks: the names alone don't say.
		juce::Rectangle<int> ramps, tracks;
		for (const auto &b : m_boxes)
			if (b.page == 3) {
				auto &r = b.title.startsWith("RAMP") ? ramps : tracks;
				r = r.isEmpty() ? b.area : r.getUnion(b.area);
			}
		g.setColour(tl::cyan);
		g.setFont(font(12.0f, false));
		g.drawFittedText("RAMPS rise from nothing to full after a note starts: use them to fade a modulation in.",
		                 ramps.withY(ramps.getY() - 26).withHeight(22), juce::Justification::centred, 1);
		g.drawFittedText("TRACKS bend a source into another shape with five points: 0 15 31 47 63 changes nothing.",
		                 tracks.withY(tracks.getY() - 26).withHeight(22), juce::Justification::centred, 1);
	}
	if (m_page == kRandom) {
		g.setColour(tl::dim);
		g.setFont(font(11.0f, false));
		const auto amount = m_rAmount.getBounds(), undo = m_rUndo.getBounds();
		g.drawFittedText("Low: a variation of this sound.\n100 %: a new patch.", amount.withY(amount.getY() - 48).withHeight(36).expanded(20, 0), juce::Justification::centred, 2);
		g.drawFittedText("UNDO returns to the sound before the last roll", undo.withY(undo.getBottom() + 14).withHeight(36), juce::Justification::centredTop, 2);
	}
}

void EditorPanel::paintOverChildren(juce::Graphics &g)
{
	if (!m_showAbout)
		return;
	g.setColour(juce::Colours::black.withAlpha(0.72f));
	g.fillRect(getLocalBounds().withTrimmedTop(kHeader));
	const auto box = juce::Rectangle<int>(0, 0, 580, 280).withCentre({kWidth / 2, kHeader + (kHeight - kHeader) / 2});
	g.setColour(tl::head);
	g.fillRoundedRectangle(box.toFloat(), 10.0f);
	g.setColour(tl::bar);
	g.drawRoundedRectangle(box.toFloat().reduced(0.75f), 10.0f, 1.5f);
	auto r = box.reduced(28, 20);
	auto top = r.removeFromTop(64);
	if (m_icon)
		m_icon->drawWithin(g, top.removeFromLeft(56).toFloat(), juce::RectanglePlacement::centred, 1.0f);
	top.removeFromLeft(14);
	if (m_word)
		m_word->drawWithin(g, top.removeFromTop(30).toFloat().withTrimmedTop(6), juce::RectanglePlacement::xLeft, 1.0f);
	g.setColour(tl::ink);
	g.setFont(font(20.0f));
	g.drawText("UNIT XP  v" UNIT_XP_VERSION, top, juce::Justification::centredLeft);
	r.removeFromTop(8);
	g.setColour(tl::dim);
	g.setFont(font(13.0f, false));
	g.drawFittedText("Full parameter editor for the Oberheim Xpander emulation.\n"
	                 "Sound engine: Lemus ob-poly-xp by lemus-dev (AGPL-3.0), running the unit's own firmware.\n"
	                 "Control numbers checked against XplorerEditor by xplorer2716 (AGPL-3.0).\nNot affiliated with Oberheim.",
	                 r.removeFromTop(74), juce::Justification::topLeft, 4);
	auto link = [&](juce::Rectangle<int> &area, const juce::String &label, const juce::String &text) {
		auto row = r.removeFromTop(24);
		g.setColour(tl::dim);
		g.drawText(label, row.removeFromLeft(80), juce::Justification::centredLeft);
		g.setColour(tl::green);
		g.drawText(text, row, juce::Justification::centredLeft);
		area = row.withWidth(juce::GlyphArrangement::getStringWidthInt(g.getCurrentFont(), text) + 4);
	};
	link(m_linkStore, "Store", kStore);
	link(m_linkMail, "Contact", kMail);
	link(m_linkSource, "Source", kSource);
}

void EditorPanel::mouseMove(const juce::MouseEvent &e)
{
	setMouseCursor(!m_showAbout && kLogo.contains(e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void EditorPanel::mouseDown(const juce::MouseEvent &e)
{
	const auto p = e.getPosition();
	if (!m_showAbout) {
		if (kLogo.contains(p))
			juce::URL(kStore).launchInDefaultBrowser();
		return;
	}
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
	juce::uint32 refused = 0;
	for (int i = 0; i < edit::kRows; ++i)
		refused |= juce::uint32(m_proc.rowRefused(i)) << i;
	const auto now = m_proc.patchName() + "|" + m_proc.learning() + juce::String(int(m_proc.multiMode()));
	if (now != m_shown || refused != m_shownRefused) {
		m_shown = now;
		m_shownRefused = refused;
		repaint();
	}
	for (auto &[p, c] : m_controls)
		if (p == m_page)
			c->refresh();
}

} // namespace xpander
