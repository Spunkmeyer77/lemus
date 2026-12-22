#include "PluginEditor.h"

namespace {
using View = xpander::HardwareView;
using Panel = xpander::EditorPanel;
constexpr const char *kUnit = "unitShown", *kEditor = "editorShown"; // in the session's state
} // namespace

XpanderEditor::XpanderEditor(XpanderProcessor &p) : AudioProcessorEditor(&p), m_proc(p), m_view(p), m_edit(p)
{
	addAndMakeVisible(m_view);
	addChildComponent(m_edit);
	m_unitToggle.setTooltip("Show or hide the Xpander's own panel");
	m_toggle.setTooltip("Show or hide the UNIT XP editor panel");
	// Hiding the only one shown brings the other back.
	m_unitToggle.onClick = [this] { shown(kUnit) ? setShown(false, true) : setShown(true, shown(kEditor)); };
	m_toggle.onClick = [this] { shown(kEditor) ? setShown(true, false) : setShown(shown(kUnit), true); };
	for (auto *b : {&m_unitToggle, &m_toggle}) {
		b->setLookAndFeel(&m_look);
		addAndMakeVisible(*b);
	}
	// REAR and ? draw on the unit's face.
	m_view.onFaceWanted = [this] {
		if (!shown(kUnit))
			setShown(true, shown(kEditor));
	};
	setResizable(true, true);
	setShown(shown(kUnit) || !shown(kEditor), shown(kEditor)); // the size (JUCE: set last in the constructor)
}

XpanderEditor::~XpanderEditor()
{
	m_unitToggle.setLookAndFeel(nullptr);
	m_toggle.setLookAndFeel(nullptr);
}

int XpanderEditor::height() const { return View::kBarHeight + (shown(kUnit) ? View::kPanelHeight : 0) + (shown(kEditor) ? Panel::kHeight : 0); }

void XpanderEditor::setShown(bool unit, bool editor)
{
	// Read first: setting the limits resizes the window, which saves its scale.
	const double scale = double(m_proc.params().state.getProperty("scale", 1.0));
	m_proc.params().state.setProperty(kUnit, unit, nullptr);
	m_proc.params().state.setProperty(kEditor, editor, nullptr);
	m_unitToggle.setButtonText(unit ? "HIDE UNIT" : "SHOW UNIT");
	m_toggle.setButtonText(editor ? "HIDE EDITOR" : "SHOW EDITOR");
	m_edit.setVisible(editor);
	const int w = View::kWidth, h = height();
	getConstrainer()->setFixedAspectRatio(0.0);
	setResizeLimits(w / 2, h / 2, w * 2, h * 2);
	getConstrainer()->setFixedAspectRatio(double(w) / h);
	setSize(juce::roundToInt(w * scale), juce::roundToInt(h * scale));
	resized();
}

void XpanderEditor::resized()
{
	if (getWidth() <= 0)
		return;
	const float scale = float(getWidth()) / float(View::kWidth);
	const auto place = [scale](juce::Component &c, int x, int y, int w, int h) {
		c.setBounds(x, y, w, h);
		c.setTransform(juce::AffineTransform::scale(scale));
	};
	// The bar is the foot of the unit's view: with the face hidden, only the bar is inside the window.
	const int bar = shown(kUnit) ? View::kPanelHeight : 0;
	place(m_view, 0, bar - View::kPanelHeight, View::kWidth, View::kHeight);
	place(m_edit, 0, bar + View::kBarHeight, Panel::kWidth, Panel::kHeight);
	// In the bar (pill height 26), left of its "?" (lemus::panel::Bar::help()).
	constexpr int tw = 120, x = View::kWidth - 10 - 36 - 34 - 10 - tw;
	place(m_toggle, x, bar + 7, tw, 26);
	place(m_unitToggle, x - 8 - tw, bar + 7, tw, 26);
	m_proc.params().state.setProperty("scale", scale, nullptr);
}
