#include "MixStrip.h"
#include "HardwareView.h"

#include <TR606Brand.h>

#include <cmath>

namespace tr606 {

namespace {
// the panel's own colours (docs/panel.json)
const juce::Colour kWall{0xffc9c9c1}, kLedge{0xffbdbdb4}, kFrame{0xffd6d6ce}, kBlack{0xff232322}, kCream{0xfff2f2ec}, kOrange{0xffc75728},
    kKey{0xffc3c6c6}, kGap{0xff3c3a36}, kDark{0xff1c1c18}, kLedOff{0xff5a1814}, kLed{0xfff8023c}, kGroove{0xff6c6c64};
const juce::String kStore = "https://ticcoross.gumroad.com/";

constexpr float kLeft0 = 25.7f, kLeft1 = 187.0f, kMain0 = 189.5f, kMain1 = 1009.5f, kRight0 = 1012.0f, kRight1 = 1173.3f;
constexpr float kBoxTop = 12.0f, kBoxBottom = 112.0f, kColumn = (kMain1 - kMain0) / float(kVoices);
constexpr float kNameY = 26.0f, kRow1 = 39.0f, kKeyH = 29.0f, kKeyGap = 6.0f, kKeyW = 50.0f;

const char *const kNames[kVoices] = {"BASS DRUM", "SNARE", "LOW TOM", "HIGH TOM", "CYMBAL", "OPEN HAT", "CLOSED HAT"};

juce::Font legend(float capH, bool bold = false)
{
	juce::FontOptions o("Helvetica Neue", capH / 0.717f, bold ? juce::Font::bold : juce::Font::plain);
	return juce::Font(bold ? o : o.withStyle("Medium"));
}

// Text whose capitals sit centred on y (a font's box is not centred on them).
void centred(juce::Graphics &g, const juce::String &t, float x, float y, const juce::Font &f, juce::Colour c, float maxW = 0)
{
	juce::GlyphArrangement ga, caps;
	ga.addLineOfText(f, t, 0, 0);
	caps.addLineOfText(f, "H", 0, 0);
	juce::Path p, h;
	ga.createPath(p);
	caps.createPath(h);
	const auto b = p.getBounds();
	const float s = maxW > 0 ? juce::jmin(1.0f, maxW / juce::jmax(1.0f, b.getWidth())) : 1.0f;
	g.setColour(c);
	g.fillPath(p, juce::AffineTransform::translation(-b.getCentreX(), -h.getBounds().getCentreY()).scaled(s, 1.0f).translated(x, y));
}

// A key as the 606's: a grey cap in a dark cut-out; lit, the cap is the light's colour.
void key(juce::Graphics &g, juce::Rectangle<float> r, const juce::String &text, bool on, juce::Colour lit, juce::Colour ink, bool hover, bool hollow = false)
{
	g.setColour(on ? kDark : kGap);
	g.fillRoundedRectangle(r, 2.5f);
	const auto cap = r.reduced(2.0f);
	const auto col = on && !hollow ? lit : kKey;
	g.setColour(col.darker(0.32f));
	g.fillRoundedRectangle(cap, 1.5f);
	const auto face = cap.withTrimmedRight(1.4f).withTrimmedBottom(1.8f);
	juce::ColourGradient grad(col.brighter(hover ? 0.22f : 0.12f), face.getX(), face.getY(), col.darker(hover ? 0.0f : 0.07f), face.getRight(), face.getBottom(), false);
	g.setGradientFill(grad);
	g.fillRoundedRectangle(face, 1.2f);
	if (hollow) {
		g.setColour(kDark);
		g.drawRoundedRectangle(face.reduced(1.5f), 1.0f, 1.4f);
	}
	centred(g, text, r.getCentreX(), r.getCentreY(), legend(7.4f, true), on && !hollow ? ink : kDark, cap.getWidth() - 7);
}
} // namespace

MixStrip::MixStrip(TR606Processor &p) : m_proc(p)
{
	setSize(kWidth, kHeight);
	setOpaque(true);
	setWantsKeyboardFocus(false);
	setMouseClickGrabsKeyboardFocus(false); // the computer keys stay the panel's
	m_icon = juce::Drawable::createFromImageData(TR606Brand::tl_icon_white_svg, TR606Brand::tl_icon_white_svgSize);
	m_wordmark = juce::Drawable::createFromImageData(TR606Brand::tl_wordmark_white_svg, TR606Brand::tl_wordmark_white_svgSize);
	for (int v = 0; v < kVoices; ++v)
		m_hits[size_t(v)] = m_proc.hits(Voice(v));
	m_outsLive = m_proc.outputsLive();
}

juce::Rectangle<float> MixStrip::buttonArea(int voice, int button)
{
	const float cx = kMain0 + kColumn * (float(voice) + 0.5f);
	const float x = button % 2 == 0 ? cx - kKeyGap / 2 - kKeyW : cx + kKeyGap / 2;
	return {x, kRow1 + float(button / 2) * (kKeyH + kKeyGap), kKeyW, kKeyH};
}
juce::Rectangle<float> MixStrip::knobArea()
{
	return juce::Rectangle<float>(50, 50).withCentre({kRight0 + (kRight1 - kRight0) * 0.27f, 65.0f});
}
juce::Rectangle<float> MixStrip::qualityArea()
{
	return juce::Rectangle<float>(kKeyW + 6, kKeyH).withCentre({kRight0 + (kRight1 - kRight0) * 0.73f, 65.0f});
}
juce::Rectangle<float> MixStrip::logoArea() { return {kLeft0 + 6, kBoxTop + 4, kLeft1 - kLeft0 - 12, 66}; }

MixStrip::Hit MixStrip::hitAt(juce::Point<float> p)
{
	Hit h;
	for (int v = 0; v < kVoices; ++v)
		for (int b = 0; b < kButtons; ++b)
			if (buttonArea(v, b).contains(p)) {
				h.voice = v;
				h.button = b;
				return h;
			}
	h.quality = qualityArea().contains(p);
	h.knob = knobArea().contains(p);
	h.logo = logoArea().contains(p);
	return h;
}

juce::RangedAudioParameter *MixStrip::param(const char *const *ids, int voice) const { return m_proc.params().getParameter(ids[voice]); }

juce::String MixStrip::tipFor(const Hit &h) const
{
	if (h.voice >= 0) {
		const juce::String n = juce::String(kNames[h.voice]).toLowerCase();
		switch (h.button) {
		case Mute: return "Mute the " + n;
		case Solo: return "Only the soloed drums play";
		case Flam: return "Double hits on the " + n + ": off, on accented steps (AC), on every hit (ALL)";
		default:
			return "Send the " + n + " to its own output instead of the mix. It stays in the mix until your DAW has that output on";
		}
	}
	if (h.knob)
		return "Time between a flam's two hits";
	if (h.quality)
		return "ECO: about half the CPU. HD: the cymbal, hats and snare circuits at twice the rate, as Lemus";
	if (h.logo)
		return "Transistor Labs store";
	return {};
}

juce::String MixStrip::tip(juce::Rectangle<float> &at) const
{
	at = m_hover.voice >= 0 ? buttonArea(m_hover.voice, m_hover.button) : m_hover.knob ? knobArea() : m_hover.quality ? qualityArea() : logoArea();
	return m_turning ? juce::String() : tipFor(m_hover);
}

void MixStrip::refresh()
{
	for (int v = 0; v < kVoices; ++v) {
		auto &lamp = m_lamp[size_t(v)];
		const auto n = m_proc.hits(Voice(v));
		const float was = lamp;
		lamp = n != m_hits[size_t(v)] ? 1.0f : lamp < 0.04f ? 0.0f : lamp * 0.72f;
		m_hits[size_t(v)] = n;
		if (lamp != was)
			repaint(juce::Rectangle<float>(kMain0 + kColumn * float(v), kNameY - 10, kColumn, 20).getSmallestIntegerContainer());
	}
	if (const auto live = m_proc.outputsLive(); live != m_outsLive) {
		m_outsLive = live;
		repaint();
	}
}

void MixStrip::paint(juce::Graphics &g)
{
	// the case carries on down from the panel, with a black sub-panel as the one above
	g.fillAll(kWall);
	g.setColour(kLedge);
	g.fillRect(0.0f, 0.0f, 5.6f, float(kHeight));
	g.fillRect(1192.6f, 0.0f, 7.4f, float(kHeight));
	g.setColour(kFrame);
	g.fillRect(5.6f, 0.0f, 1187.0f, float(kHeight));
	g.setColour(kGroove);
	g.fillRect(0.0f, 0.0f, float(kWidth), 1.2f);
	g.setColour(kBlack);
	g.fillRect(16.1f, 6.0f, 1166.0f, 112.0f);
	g.setColour(kCream);
	for (const auto &[a, b] : {std::pair{kLeft0, kLeft1}, {kMain0, kMain1}, {kRight0, kRight1}})
		g.drawRoundedRectangle(juce::Rectangle<float>(a, kBoxTop, b - a, kBoxBottom - kBoxTop).reduced(0.8f), 2.0f, 1.6f);

	// the maker, the name, the version
	{
		const float cx = (kLeft0 + kLeft1) / 2;
		const juce::Rectangle<float> icon(26, 30), word(118, 11.2f);
		const auto name = legend(14.5f, true);
		juce::GlyphArrangement ga;
		ga.addLineOfText(name, TR6OH6_NAME, 0, 0);
		const float nameW = ga.getBoundingBox(0, -1, false).getWidth(), all = icon.getWidth() + 8 + nameW, x = cx - all / 2;
		if (m_icon)
			m_icon->drawWithin(g, icon.withPosition(x, 21), juce::RectanglePlacement::centred, 1.0f);
		centred(g, TR6OH6_NAME, x + icon.getWidth() + 8 + nameW / 2, 36, name, kCream);
		if (m_wordmark)
			m_wordmark->drawWithin(g, word.withPosition(cx - word.getWidth() / 2, 63), juce::RectanglePlacement::centred, 1.0f);
		centred(g, juce::String("VERSION ") + TR6OH6_VERSION, cx, 94, legend(7.0f), kCream.withAlpha(0.8f));
	}

	for (int v = 0; v < kVoices; ++v) {
		const float x0 = kMain0 + kColumn * float(v), cx = x0 + kColumn / 2;
		if (v > 0) {
			g.setColour(kCream.withAlpha(0.35f));
			g.fillRect(x0 - 0.5f, kBoxTop + 8, 1.0f, kBoxBottom - kBoxTop - 16);
		}
		const bool heard = (m_proc.audible() & bitOf(Voice(v))) != 0;
		// the name, its lamp at its left, the two centred together
		const auto f = legend(7.6f, true);
		juce::GlyphArrangement ga;
		ga.addLineOfText(f, kNames[v], 0, 0);
		const float w = ga.getBoundingBox(0, -1, false).getWidth(), d = 7, all = d + 6 + w;
		const auto lamp = juce::Rectangle<float>(d, d).withCentre({cx - all / 2 + d / 2, kNameY});
		const float l = m_lamp[size_t(v)];
		if (l > 0) {
			g.setColour(kLed.withAlpha(0.3f * l));
			g.fillEllipse(lamp.expanded(3.5f));
		}
		g.setColour(kLedOff.interpolatedWith(kLed, l));
		g.fillEllipse(lamp);
		centred(g, kNames[v], cx - all / 2 + d + 6 + w / 2, kNameY, f, kCream.withAlpha(heard ? 1.0f : 0.38f));

		auto on = [&](const char *const *ids) { return param(ids, v)->getValue() > 0.25f; };
		auto hover = [&](int b) { return m_hover.voice == v && m_hover.button == b; };
		key(g, buttonArea(v, Mute), "MUTE", on(TR606Processor::kMuteIds), juce::Colour(0xffd8203c), kCream, hover(Mute));
		key(g, buttonArea(v, Solo), "SOLO", on(TR606Processor::kSoloIds), kOrange, kCream, hover(Solo));
		const float flam = param(TR606Processor::kFlamIds, v)->getValue();
		key(g, buttonArea(v, Flam), flam > 0.75f ? "FLAM ALL" : flam > 0.25f ? "FLAM AC" : "FLAM", flam > 0.25f, kOrange, kCream, hover(Flam));
		// OUT chosen but not on in the host: the key outlined, the drum still in the mix
		const bool own = on(TR606Processor::kOutIds), live = (m_outsLive & bitOf(Voice(v))) != 0;
		key(g, buttonArea(v, Out), own ? "OUT " + juce::String(v + 1) : juce::String("OUT"), own, kDark, kCream, hover(Out), own && !live);
	}

	// the flams' spacing, the quality
	const auto k = knobArea(), q = qualityArea();
	auto *time = m_proc.params().getParameter(TR606Processor::kFlamTimeId);
	centred(g, "FLAM TIME", k.getCentreX(), kNameY, legend(7.0f, true), kCream);
	HardwareView::drawSmallKnob(g, k.getCentre(), k.getWidth(), time->getValue(), m_hover.knob || m_turning);
	centred(g, time->getCurrentValueAsText(), k.getCentreX(), 100, legend(6.8f), kCream.withAlpha(0.8f));
	const bool hd = m_proc.params().getParameter(TR606Processor::kQualityId)->getValue() > 0.5f;
	centred(g, "QUALITY", q.getCentreX(), kNameY, legend(7.0f, true), kCream);
	key(g, q, hd ? "HD" : "ECO", hd, kOrange, kCream, m_hover.quality);
	centred(g, hd ? "FULL RATE" : "LOW CPU", q.getCentreX(), 100, legend(6.8f), kCream.withAlpha(0.8f));
}

void MixStrip::step(juce::RangedAudioParameter *p, bool back)
{
	const int n = p->getNumSteps(), at = juce::roundToInt(p->getValue() * float(n - 1));
	p->beginChangeGesture();
	p->setValueNotifyingHost(float((at + (back ? n - 1 : 1)) % n) / float(n - 1));
	p->endChangeGesture();
}

void MixStrip::mouseMove(const juce::MouseEvent &e)
{
	const auto h = hitAt(e.position);
	if (h == m_hover)
		return;
	m_hover = h;
	setMouseCursor(h.logo ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
	getParentComponent() != nullptr ? getParentComponent()->repaint() : repaint(); // its tip stands over the panel
}

void MixStrip::mouseExit(const juce::MouseEvent &)
{
	m_hover = {};
	getParentComponent() != nullptr ? getParentComponent()->repaint() : repaint();
}

void MixStrip::mouseDown(const juce::MouseEvent &e)
{
	const auto h = hitAt(e.position);
	if (h.voice >= 0) {
		const char *const *ids[] = {TR606Processor::kMuteIds, TR606Processor::kSoloIds, TR606Processor::kFlamIds, TR606Processor::kOutIds};
		step(param(ids[h.button], h.voice), e.mods.isPopupMenu());
	} else if (h.quality) {
		step(m_proc.params().getParameter(TR606Processor::kQualityId), false);
	} else if (h.logo) {
		juce::URL(kStore).launchInDefaultBrowser();
	} else if (h.knob) {
		auto *p = m_proc.params().getParameter(TR606Processor::kFlamTimeId);
		m_turning = true;
		m_turnFrom = p->getValue();
		m_turnY = e.position.y;
		p->beginChangeGesture();
	}
	repaint();
}

void MixStrip::mouseDrag(const juce::MouseEvent &e)
{
	if (!m_turning)
		return;
	m_proc.params().getParameter(TR606Processor::kFlamTimeId)->setValueNotifyingHost(
	    juce::jlimit(0.0f, 1.0f, m_turnFrom + (m_turnY - e.position.y) / (e.mods.isShiftDown() ? 1200.0f : 240.0f)));
	repaint();
}

void MixStrip::mouseUp(const juce::MouseEvent &)
{
	if (m_turning)
		m_proc.params().getParameter(TR606Processor::kFlamTimeId)->endChangeGesture();
	m_turning = false;
	repaint();
}

void MixStrip::mouseDoubleClick(const juce::MouseEvent &e)
{
	if (hitAt(e.position).knob) {
		auto *p = m_proc.params().getParameter(TR606Processor::kFlamTimeId);
		p->setValueNotifyingHost(p->getDefaultValue());
		repaint();
	}
}

void MixStrip::mouseWheelMove(const juce::MouseEvent &e, const juce::MouseWheelDetails &w)
{
	if (!hitAt(e.position).knob)
		return;
	auto *p = m_proc.params().getParameter(TR606Processor::kFlamTimeId);
	p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + w.deltaY * 0.1f));
	repaint();
}

} // namespace tr606
