import sys
from PIL import Image
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image as RLImage, Table,
                                TableStyle, KeepTogether, PageBreak, NextPageTemplate, CondPageBreak)

VERSION = sys.argv[1]
OUT = sys.argv[2]
YEL = colors.HexColor('#3b6ccc'); DARK = colors.HexColor('#1c1c1f'); INK = colors.HexColor('#1c1e23')
GREY = colors.HexColor('#5b616c'); RED = colors.HexColor('#b3261e')

for i in range(1, 6):
    Image.open(f'editor-page{i}.png').crop((0, 308, 2510, 1130)).save(f'panel{i}.png')
Image.open('editor-page1.png').save('full.png')

W, H = A4
body = ParagraphStyle('b', fontName='Helvetica', fontSize=10, leading=14.5, spaceAfter=6, textColor=INK)
h1 = ParagraphStyle('h1', fontName='Helvetica-Bold', fontSize=17, leading=21, spaceBefore=6, spaceAfter=8, textColor=INK)
h2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=12, leading=15, spaceBefore=6, spaceAfter=4, textColor=GREY)
small = ParagraphStyle('s', parent=body, fontSize=8.5, leading=11.5, textColor=GREY)
warn = ParagraphStyle('w', parent=body, textColor=RED)


def cover(c, d):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(YEL); c.rect(0, H - 8 * mm, W, 8 * mm, fill=1, stroke=0)
    c.drawImage('tl_icon_white.png', W / 2 - 22 * mm, H - 95 * mm, 44 * mm, 50 * mm, mask='auto', preserveAspectRatio=True)
    c.drawImage('tl_wordmark_white.png', W / 2 - 60 * mm, H - 115 * mm, 120 * mm, 12 * mm, mask='auto', preserveAspectRatio=True)
    c.setFillColor(colors.white); c.setFont('Helvetica-Bold', 34)
    c.drawCentredString(W / 2, H - 145 * mm, 'UNIT 1000')
    c.setFont('Helvetica', 13); c.setFillColor(colors.HexColor('#c9ced6'))
    c.drawCentredString(W / 2, H - 155 * mm, 'Oberheim Matrix-1000 emulation with a full parameter editor')
    c.setFillColor(YEL); c.setFont('Helvetica-Bold', 14)
    c.drawCentredString(W / 2, H - 168 * mm, d.title_extra + '   \u00b7   Version ' + VERSION)
    c.drawImage('panel1.png', 20 * mm, 40 * mm, W - 40 * mm, (W - 40 * mm) * 412 / 1255, preserveAspectRatio=True)
    c.setFont('Helvetica', 9); c.setFillColor(colors.HexColor('#8d94a0'))
    c.drawCentredString(W / 2, 22 * mm, 'Sound engine: Lemus ob-poly-1000 (AGPL-3.0). Not affiliated with Oberheim.')
    c.drawCentredString(W / 2, 16 * mm, 'ticcoross@gmail.com   \u00b7   https://ticcoross.gumroad.com/')
    c.restoreState()


def normal(c, d):
    c.saveState()
    c.setFillColor(YEL); c.rect(0, H - 4 * mm, W, 4 * mm, fill=1, stroke=0)
    c.setFont('Helvetica', 8); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, f'UNIT 1000 {VERSION}  \u00b7  Transistor Labs  \u00b7  {d.title_extra}')
    c.drawRightString(W - 18 * mm, 10 * mm, str(d.page))
    c.restoreState()


def doc(path, title_extra, story):
    d = BaseDocTemplate(path, pagesize=A4, title=f'UNIT 1000 {title_extra}', author='Transistor Labs')
    d.title_extra = title_extra
    fr = Frame(18 * mm, 18 * mm, W - 36 * mm, H - 36 * mm, id='f')
    d.addPageTemplates([PageTemplate('cover', [fr], onPage=cover), PageTemplate('normal', [fr], onPage=normal)])
    d.build([NextPageTemplate('normal'), PageBreak()] + story)


def img(path, width=W - 36 * mm):
    im = Image.open(path)
    return RLImage(path, width, width * im.height / im.width)


def chapter(title, *items):
    # A chapter never breaks across pages: it moves whole to the next page if it doesn't fit.
    out = [Paragraph(title, h1)]
    for it in items:
        out.append(it)
        if isinstance(it, (RLImage, Table)):
            out.append(Spacer(1, 6))
    return KeepTogether(out + [Spacer(1, 8)])


cell = ParagraphStyle('c', fontName='Helvetica', fontSize=8.5, leading=10.5, textColor=INK)
cellh = ParagraphStyle('ch', parent=cell, fontName='Helvetica-Bold', textColor=colors.white)


def table(rows, widths):
    rows = [[Paragraph(str(x), cellh if r == 0 else cell) for x in row] for r, row in enumerate(rows)]
    t = Table(rows, colWidths=widths, repeatRows=1)
    t.setStyle(TableStyle([
        ('BACKGROUND', (0, 0), (-1, 0), YEL), ('TEXTCOLOR', (0, 0), (-1, 0), colors.white),
        ('FONTNAME', (0, 0), (-1, 0), 'Helvetica-Bold'), ('FONTNAME', (0, 1), (-1, -1), 'Helvetica'),
        ('FONTSIZE', (0, 0), (-1, -1), 8.5), ('LEADING', (0, 0), (-1, -1), 10.5),
        ('ROWBACKGROUNDS', (0, 1), (-1, -1), [colors.white, colors.HexColor('#f3f4f6')]),
        ('GRID', (0, 0), (-1, -1), 0.3, colors.HexColor('#d6d9de')), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
        ('TOPPADDING', (0, 0), (-1, -1), 3), ('BOTTOMPADDING', (0, 0), (-1, -1), 3)]))
    return t


P = lambda t, s=body: Paragraph(t, s)
cw = (W - 36 * mm)

manual = [
    chapter('Introduction',
            P('<b>UNIT 1000</b> is the Lemus <b>ob-poly-1000</b> emulation of the Oberheim Matrix-1000, running the '
              'real OS 1.11 firmware, with an editing panel added under the unit\u2019s face. The Matrix-1000 has no '
              'knobs of its own: every sound was edited from a computer or a Matrix-6. UNIT 1000 gives you every '
              'parameter of the patch as a knob or a selector, all automatable from your DAW.'),
            P('Each change is sent into the emulated unit exactly as a hardware editor would send it to the real one '
              '(Oberheim\u2019s Remote Parameter Edit SysEx), so the sound is the firmware\u2019s own. When you change '
              'patch, the editor reads the patch back from the unit and the knobs move to match.'),
            img('full.png')),
    chapter('System Requirements',
            table([['', 'Requirement'],
                   ['macOS', 'macOS 12 Monterey or later, Apple Silicon or Intel (Universal)'],
                   ['Windows', 'Windows 10 or 11, 64-bit'],
                   ['Formats', 'Audio Unit and VST3 (macOS), VST3 (Windows), standalone app'],
                   ['Host', 'Any AU or VST3 instrument host, e.g. Ableton Live 11 or later'],
                   ['CPU', 'About 9 % of one core for a six-note chord at 48 kHz'],
                   ['ROMs', 'The Matrix-1000 OS 1.11 and patch ROMs (the same files ob-poly-1000 uses)']],
                  [30 * mm, cw - 30 * mm])),
    chapter('Installation',
            P('<b>macOS:</b> open <i>UNIT-1000-' + VERSION + '-macOS.pkg</i> and follow the installer. It installs '
              'the Audio Unit, the VST3 and the standalone app (Customize lets you skip any of them).'),
            P('<b>Windows:</b> run <i>UNIT-1000-' + VERSION + '-Windows-Setup.exe</i>.'),
            P('Then rescan plug-ins in your DAW (Ableton Live: Settings \u2192 Plug-Ins, hold Option/Alt and click '
              'Rescan). UNIT 1000 appears under <b>Transistor Labs</b>. It installs beside ob-poly-1000 and does '
              'not replace it.'),
            Paragraph('macOS security warning', h2),
            P('The installer is not notarised by Apple, so the first time you open it macOS says it cannot be opened '
              'because Apple cannot check it for malicious software. To open it:', warn),
            P('1. Click <b>Done</b> (or OK) in the warning.<br/>2. Open <b>System Settings \u2192 Privacy &amp; '
              'Security</b>.<br/>3. Scroll down to the message about the installer and click <b>Open Anyway</b>.<br/>'
              '4. Confirm with your password, then click <b>Open</b>.<br/>'
              'You can also right-click (Control-click) the .pkg in Finder and choose <b>Open</b>.')),
    chapter('ROMs',
            P('The emulation runs the real firmware, so it needs the ROM files. UNIT 1000 looks for them in the '
              'same ROM folder as Lemus ob-poly-1000: if ob-poly-1000 already works on your computer, UNIT 1000 '
              'works straight away. Otherwise press <b>ROMs</b> in the top bar to see the files needed and where to '
              'put them. The optional factory bank file fills patches 000-199.'),
            P('The first time the unit starts on a computer it calibrates itself, as the real one does. This takes a '
              'while once and is then remembered.', small)),
    chapter('The window',
            P('The top half is the Matrix-1000 itself: the patch keys, the display, VOLUME and POWER work as on the '
              'unit. Under it is the editing panel:'),
            table([['Part', 'What it does'],
                   ['Pages', 'DCO / VCF, ENVELOPES, LFO / MISC and MATRIX: the four groups of parameters.'],
                   ['READ PATCH', 'Reads the patch in the unit\u2019s edit buffer into the knobs now. The editor also '
                                  'does this by itself after a patch change and every couple of seconds while you are '
                                  'not editing.'],
                   ['ABOUT', 'Version, credits and links.'],
                   ['Version', 'The version number is shown next to MATRIX EDITOR.'],
                   ['Knobs', 'Drag up/down; double-click for the default. Signed amounts show their sign and fill '
                             'from the centre.'],
                   ['Selectors', 'Click to choose a setting from the list.']],
                  [30 * mm, cw - 30 * mm]),
            Spacer(1, 4),
            P('<b>Editing is like the real unit:</b> changes go to the edit buffer. To keep a sound in one of patches '
              '000-199, store it from the unit as the owner\u2019s manual describes, or simply save your DAW project: '
              'the unit\u2019s memory and edit buffer are saved with the session.', small)),
    chapter('Page 1: DCO / VCF',
            img('panel1.png'),
            table([['Section', 'Parameters'],
                   ['DCO 1', 'Freq, Shape, PW, Wave (Off/Pulse/Wave/Both), LFO 1 Mod, PW LFO 2, Sync, Levers, '
                             'Keys/Porta, Click'],
                   ['DCO 2', 'Freq, Detune, Shape, PW, Wave (adds Noise), LFO 1 Mod, PW LFO 2, Mix (DCO 1/DCO 2 '
                             'balance), Levers, Keys/Porta, Click'],
                   ['VCF / VCA', 'Freq (0-127), Resonance, ENV 1 Mod, Pressure, FM Amount, FM ENV 3, FM Pressure, '
                                 'Keys/Porta, VCA 1, VCA 1 Velocity, VCA 2 ENV 2, Levers']],
                  [28 * mm, cw - 28 * mm])),
    chapter('Page 2: ENVELOPES',
            img('panel2.png'),
            P('Three DADSR envelopes, each with Delay, Attack, Decay, Sustain, Release, Amp, Velocity (amount), '
              'Trigger mode (single/multi, reset, external), Mode (Normal, DADR, Free Run, Both) and LFO Trig '
              '(Gated, LFO 1, Gated LFO 1). ENV 1 is normally routed to the filter and ENV 2 to VCA 2.')),
    chapter('Page 3: LFO / MISC',
            img('panel3.png'),
            table([['Section', 'Parameters'],
                   ['LFO 1 / 2', 'Speed, Amp, Wave (Triangle, Saw Up, Saw Down, Square, Random, Noise, Sampled), '
                                 'Pressure (LFO 1) or Keyboard (LFO 2) speed mod, Ramp amount, Trigger, Retrigger '
                                 'point, Lag, Sample source'],
                   ['Ramps', 'Ramp 1 and 2 Rate and Trigger'],
                   ['Portamento', 'Rate, Velocity, Mode (Linear, Constant, Exponential), Legato'],
                   ['Keys', 'Key Mode (Reassign, Rotate, Unison, Reassign Rob)'],
                   ['Tracking', 'Track Source and the five Track Points of the tracking generator']],
                  [28 * mm, cw - 28 * mm])),
    chapter('Page 4: MATRIX',
            img('panel4.png'),
            P('The Matrix-1000\u2019s ten modulation buses. Each has a <b>Source</b>, an <b>Amount</b> (-63 to +63) '
              'and a <b>Destination</b>. Set the source or destination to Off to free a bus.'),
            P('<b>Sources:</b> ENV 1-3, LFO 1-2, Vibrato, Ramp 1-2, Keyboard, Portamento, Tracking, Keyboard Gate, '
              'Velocity, Release Velocity, Pressure, Pedal 1-2, Lever 1-3.', small),
            P('<b>Destinations:</b> DCO 1/2 Freq, PW and Shape, Mix, VCF FM, VCF Freq, VCF Resonance, VCA 1-2, the '
              'Delay, Attack, Decay, Release and Amp of each envelope, LFO 1/2 Speed and Amp, Portamento Time.', small)),
    chapter('Automation and MIDI',
            P('Every knob and selector is a plugin parameter with a clear name (for example \u201cVCF Freq\u201d or '
              '\u201cMod 3 Amount\u201d). In Ableton Live, click <b>Configure</b> in the device title bar and move a '
              'control to add it, then automate it, map it to MIDI or play it from Push.'),
            P('Patch changes from MIDI program change messages, the panel\u2019s keys or Bank Lock all work as on the '
              'unit; the knobs follow a moment later.')),
    chapter('Credits and License',
            P('UNIT 1000 is made by <b>Transistor Labs</b>. Contact: ticcoross@gmail.com. Store: '
              'https://ticcoross.gumroad.com/'),
            P('The sound engine is <b>Lemus ob-poly-1000</b> by lemus-dev (https://github.com/lemus-dev/lemus), '
              'licensed under the GNU Affero General Public License v3. UNIT 1000 is released under the same '
              'license; its full source is at https://github.com/Spunkmeyer77/lemus.'),
            P('Oberheim and Matrix-1000 are trademarks of their owners, used only to describe what is emulated. '
              'UNIT 1000 is not affiliated with Oberheim.', small)),
]

history = [
    chapter('Update History',
            P('UNIT 1000 by Transistor Labs. Newest version first.'),
            Paragraph('Version 1.1.6', h2),
            P('\u2022 Corrected names: \u201cKeys\u201d and \u201cPorta\u201d were exchanged in DCO 2 and the VCF, and the '
              'envelopes\u2019 LFO Trig settings were misnamed. Sounds and projects do not change.<br/>'
              '\u2022 Clearer names for the Porta Mode settings.<br/>'
              '\u2022 RANDOM: Keep it playable gives an audible sound nearly every time.<br/>'
              '\u2022 The user manual describes every control.'),
            Paragraph('Version 1.1.5', h2),
            P('\u2022 Knobs respond in real time: a cutoff sweep, or any other knob move, no longer freezes the sound.<br/>'
              '\u2022 ENV 1 Sustain now works (it was changing ENV 2 Amplitude, a fault of the original firmware).<br/>'
              '\u2022 VCA 2 ENV 2 set to 0 no longer crashes the unit (a fault of the original firmware).'),
            Paragraph('Version 1.1.4', h2),
            P('\u2022 A preset in My presets that is identical to a patch in the unit (such as the imported factory '
              'banks) now also selects that patch number, so the unit\u2019s display follows.'),
            Paragraph('Version 1.1.3', h2),
            P('\u2022 HIDE EDITOR / SHOW EDITOR in the unit\u2019s bar: shrink the window to the unit\u2019s own panel and '
              'back. The choice is saved with your project.'),
            Paragraph('Version 1.1.2', h2),
            P('\u2022 Unit patches chosen in PRESETS are selected by typing their number on the unit\u2019s panel keys, '
              'so the display always follows, whatever the unit\u2019s MIDI settings.'),
            Paragraph('Version 1.1.1', h2),
            P('\u2022 Unit patches chosen in PRESETS are now selected on the unit itself, so its display shows the patch '
              'number.<br/>'
              '\u2022 Favourite stars are brighter blue and larger.'),
            Paragraph('Version 1.1.0', h2),
            P('\u2022 New PRESETS page: the names of the unit\u2019s 1000 patches, read from the unit; My presets library '
              'with long names, categories and favourites; search; save, overwrite, rename and delete.<br/>'
              '\u2022 LOAD SYSEX imports Matrix-1000 and Matrix-6 .syx files; EXPORT SYX saves the current sound as .syx.<br/>'
              '\u2022 STORE TO UNIT stores the current sound into the unit\u2019s memory (000-199).<br/>'
              '\u2022 Preset display with arrow buttons in the header; READ PATCH moved to the PRESETS page.<br/>'
              '\u2022 User manual updated.'),
            Paragraph('Version 1.0.2', h2),
            P('\u2022 New RANDOM page: randomize all or part of the patch, with Amount, Keep it playable and UNDO.<br/>'
              '\u2022 Matrix sources now read Lever 1 (Bend), Lever 2 (Mod Wheel) and Pressure (Aftertouch).<br/>'
              '\u2022 Clicking the Transistor Labs logo opens the Transistor Labs store.<br/>'
              '\u2022 User manual updated.'),
            Paragraph('Version 1.0.1', h2),
            P('\u2022 Knob edits no longer lag: only the latest value of each knob is sent, one at a time, after your '
              'notes.<br/>'
              '\u2022 Notes from your keyboard are no longer held back: the editor no longer reads the patch on a timer, '
              'only after a patch change or READ PATCH.<br/>'
              '\u2022 New user manual, with real-time control through the modulation matrix, the ROMs and Oberheim '
              'history.'),
            Paragraph('Version 1.0.0', h2),
            P('\u2022 First release.<br/>'
              '\u2022 Editing panel under the Matrix-1000 face with every sound parameter of the patch: DCO 1, DCO 2, '
              'VCF/VCA, three envelopes, two LFOs, ramps, portamento, key mode, tracking and the ten-bus modulation '
              'matrix.<br/>'
              '\u2022 Every control is an automatable plugin parameter.<br/>'
              '\u2022 Edits go into the emulated unit as Remote Parameter Edit SysEx; the knobs read the patch back '
              'after patch changes and with READ PATCH.<br/>'
              '\u2022 Transistor Labs branding, About box and version display.<br/>'
              '\u2022 Sound engine: Lemus ob-poly-1000 0.1.3.')),
]

if OUT == 'manual':
    doc(f'UNIT 1000 {VERSION} Manual.pdf', 'User Manual', manual)
else:
    doc(f'UNIT 1000 {VERSION} Update History.pdf', 'Update History', history)
