// xpanderpanelshot <dir>: the whole window and every page of the editor as PNGs, without ROMs (the
// unit's displays are dark). The controls hold made-up values. Also checks the CC map.
#include "PluginEditor.h"

#include <cstdio>

static void save(juce::Component &c, const juce::File &f, float scale)
{
	const auto img = c.createComponentSnapshot(c.getLocalBounds(), true, scale);
	f.deleteFile();
	juce::FileOutputStream out(f);
	juce::PNGImageFormat().writeImageToStream(img, out);
}

int main(int argc, char **argv)
{
	juce::ScopedJuceInitialiser_GUI gui;
	const auto dir = juce::File::getCurrentWorkingDirectory().getChildFile(argc > 1 ? argv[1] : ".");
	dir.createDirectory();
	XpanderProcessor p({}, {});
	juce::Random r(7);
	for (const auto &q : xpander::edit::params())
		p.params().getParameter(q.id)->setValueNotifyingHost(q.mask != 0 ? float(r.nextInt(3) == 0) : r.nextFloat());
	for (int i = 1; i <= 9; ++i)
		for (const char *k : {"_src", "_amt", "_dst"})
			p.params().getParameter("mod" + juce::String(i) + k)->setValueNotifyingHost(r.nextFloat() * 0.95f);

	int fails = p.ccOf("vcf_freq") != 74;
	p.setCc("vco1_freq", 74); // takes the controller over
	fails += p.ccOf("vcf_freq") != -1 || p.ccOf("vco1_freq") != 74;
	juce::MemoryBlock state;
	p.getStateInformation(state);
	XpanderProcessor q({}, {});
	q.setStateInformation(state.getData(), int(state.getSize()));
	fails += q.ccOf("vco1_freq") != 74 || q.ccOf("vcf_res") != 71;
	for (auto *a : p.getParameters())
		if (auto *w = dynamic_cast<juce::RangedAudioParameter *>(a))
			fails += std::abs(w->getValue() - q.params().getParameter(w->getParameterID())->getValue()) > 1e-4f;
	std::printf("%s the state brings back %d parameters and the CC map\n", fails ? "FAIL" : "ok  ", int(p.getParameters().size()));

	std::unique_ptr<juce::AudioProcessorEditor> e(p.createEditor());
	save(*e, dir.getChildFile("window.png"), 1.0f);
	// HIDE UNIT, HIDE EDITOR: the window's height in each state, at a smaller scale too
	auto press = [&](const juce::String &text) {
		for (auto *c : e->getChildren())
			if (auto *b = dynamic_cast<juce::TextButton *>(c); b != nullptr && b->getButtonText() == text) {
				b->onClick();
				return true;
			}
		return false;
	};
	int wrong = 0;
	for (const double s : {1.0, 0.7}) {
		auto is = [&](int h) { return std::abs(e->getHeight() - h * s) <= 1.5 && std::abs(e->getWidth() - 1514 * s) <= 1.5; };
		e->setSize(juce::roundToInt(1514 * s), juce::roundToInt(1055 * s));
		wrong += !is(1055);
		wrong += !press("HIDE UNIT") || !is(492);
		if (s == 1.0)
			save(*e, dir.getChildFile("editor-only.png"), 1.0f);
		{ // the choice is in the session
			juce::MemoryBlock m;
			p.getStateInformation(m);
			q.setStateInformation(m.getData(), int(m.getSize()));
			std::unique_ptr<juce::AudioProcessorEditor> again(q.createEditor());
			wrong += again->getHeight() != e->getHeight();
			q.editorBeingDeleted(again.get());
		}
		wrong += !press("HIDE EDITOR") || !is(603); // the last one shown: the other comes back
		if (s == 1.0)
			save(*e, dir.getChildFile("unit-only.png"), 1.0f);
		wrong += !press("SHOW EDITOR") || !is(1055);
		wrong += !press("HIDE EDITOR") || !is(603) || !press("HIDE UNIT") || !is(492) || !press("SHOW UNIT") || !is(1055);
	}
	std::printf("%s the unit and the editor hide and show, the window follows\n", wrong ? "FAIL" : "ok  ");
	fails += wrong;
	xpander::EditorPanel panel(p);
	for (int i = 0; i <= 5; ++i) {
		panel.showPageForTests(i);
		save(panel, dir.getChildFile("page" + juce::String(i) + ".png"), 1.3f);
	}
	return fails != 0;
}
