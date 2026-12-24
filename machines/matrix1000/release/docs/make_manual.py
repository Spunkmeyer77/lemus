"""UNIT 1000 user manual (Transistor Labs). python3 make_manual.py <version> <shots dir>"""
import sys
from PIL import Image
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.graphics.shapes import Drawing, Rect, String, Line, Circle, Polygon
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Image as RLImage, Table,
                                TableStyle, KeepTogether, PageBreak, NextPageTemplate, Flowable)

VERSION, SHOTS = sys.argv[1], sys.argv[2]
BLUE = colors.HexColor('#3b6ccc'); FACE = colors.HexColor('#1c1c1f'); INK = colors.HexColor('#1c1e23')
GREY = colors.HexColor('#5b616c'); RED = colors.HexColor('#c2363a'); LIGHT = colors.HexColor('#eef2fa')
W, H = A4
CW = W - 36 * mm

for i in range(1, 9):
    Image.open(f'{SHOTS}/editor-page{i}.png').crop((0, 308, 2510, 1130)).save(f'panel{i}.png')
Image.open(f'{SHOTS}/editor-page1.png').crop((0, 0, 2510, 306)).save('face.png')
Image.open(f'{SHOTS}/editor-page1.png').save('full.png')
# The sections, one by one (the shots are at 2x).
for name, page, area in (('dco1', 1, (40, 474, 844, 1054)), ('dco2', 1, (852, 474, 1656, 1054)), ('vcf', 1, (1664, 474, 2468, 1054)),
                         ('env1', 2, (156, 404, 2352, 638)), ('lfo1', 3, (136, 474, 748, 1054)), ('lfo2', 3, (756, 474, 1368, 1054)),
                         ('misc', 3, (1376, 474, 2372, 1054))):
    Image.open(f'{SHOTS}/editor-page{page}.png').crop(area).save(f'sec_{name}.png')

body = ParagraphStyle('b', fontName='Helvetica', fontSize=10, leading=14.5, spaceAfter=6, textColor=INK)
h1 = ParagraphStyle('h1', fontName='Helvetica-Bold', fontSize=18, leading=22, spaceAfter=8, textColor=INK)
h2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=12, leading=15, spaceBefore=6, spaceAfter=4, textColor=BLUE)
small = ParagraphStyle('s', parent=body, fontSize=8.5, leading=11.5, textColor=GREY)
cell = ParagraphStyle('c', fontName='Helvetica', fontSize=8.8, leading=11, textColor=INK)
cellh = ParagraphStyle('ch', parent=cell, fontName='Helvetica-Bold', textColor=colors.white)
mono = ParagraphStyle('m', parent=cell, fontName='Courier', fontSize=8.5)
P = lambda t, s=body: Paragraph(t, s)


class Rule(Flowable):
    """The blue Oberheim-style stripe under a chapter title."""
    def wrap(self, aw, ah):
        return aw, 6
    def draw(self):
        self.canv.setFillColor(BLUE)
        self.canv.rect(0, 2, 40 * mm, 2.2, fill=1, stroke=0)


def box(items, colour=BLUE, bg=LIGHT, title=None):
    content = ([P(f'<b>{title}</b>', ParagraphStyle('bt', parent=body, textColor=colour))] if title else []) + items
    t = Table([[content]], colWidths=[CW])
    t.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, -1), bg), ('LINEBEFORE', (0, 0), (0, -1), 3, colour),
                           ('LEFTPADDING', (0, 0), (-1, -1), 10), ('RIGHTPADDING', (0, 0), (-1, -1), 10),
                           ('TOPPADDING', (0, 0), (-1, -1), 7), ('BOTTOMPADDING', (0, 0), (-1, -1), 5)]))
    return t


def table(rows, widths, styles=None):
    rows = [[x if isinstance(x, Flowable) else Paragraph(str(x), cellh if r == 0 else (styles or {}).get(c, cell))
             for c, x in enumerate(row)] for r, row in enumerate(rows)]
    t = Table(rows, colWidths=widths, repeatRows=1)
    t.setStyle(TableStyle([
        ('BACKGROUND', (0, 0), (-1, 0), BLUE),
        ('ROWBACKGROUNDS', (0, 1), (-1, -1), [colors.white, colors.HexColor('#f3f4f6')]),
        ('GRID', (0, 0), (-1, -1), 0.3, colors.HexColor('#d6d9de')), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
        ('TOPPADDING', (0, 0), (-1, -1), 3), ('BOTTOMPADDING', (0, 0), (-1, -1), 3)]))
    return t


def img(path, width=CW):
    im = Image.open(path)
    return RLImage(path, width, width * im.height / im.width)


def chapter(title, *items, new_page=False):
    # A chapter never breaks across pages: if it doesn't fit, it moves whole to the next page.
    out = [P(title, h1), Rule(), Spacer(1, 4)]
    for it in items:
        out.append(it)
        if isinstance(it, (RLImage, Table, Drawing)):
            out.append(Spacer(1, 7))
    return ([PageBreak()] if new_page else []) + [KeepTogether(out + [Spacer(1, 10)])]


# ---------------------------------------------------------------- graphics

def envelope():
    """The envelope's stages."""
    d = Drawing(CW, 40 * mm)
    base, top, sus = 9 * mm, 34 * mm, 22 * mm
    xs = [4 * mm, 26 * mm, 58 * mm, 88 * mm, 130 * mm, 165 * mm]
    ys = [base, base, top, sus, sus, base]
    for a, b, n in zip(range(5), range(1, 6), ('DELAY', 'ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE')):
        d.add(Line(xs[a], ys[a], xs[b], ys[b], strokeColor=BLUE, strokeWidth=2.4))
        d.add(Line(xs[b], base - 3, xs[b], top + 6, strokeColor=colors.HexColor('#c9ced6'), strokeWidth=0.6, strokeDashArray=[2, 2]))
        d.add(String((xs[a] + xs[b]) / 2, 3.5 * mm, n, fontName='Helvetica-Bold', fontSize=8, fillColor=INK, textAnchor='middle'))
    for x, t in ((xs[0], 'key down'), (xs[4], 'key up')):
        d.add(String(x + 3, top + 3, t, fontName='Helvetica-Oblique', fontSize=7.5, fillColor=GREY))
    return d


def ref(rows, w=(32, 24)):
    a, b = w[0] * mm, w[1] * mm
    return table([['Control', 'Range', 'What it is for']] + [[f'<b>{x}</b>', y, z] for x, y, z in rows], [a, b, CW - a - b])


def timeline():
    events = [('1969', 'Oberheim\nElectronics'), ('1974', 'SEM'), ('1975', 'Two / Four\nVoice'), ('1977', 'OB-1'),
              ('1979', 'OB-X'), ('1980', 'OB-Xa'), ('1983', 'OB-8'), ('1984', 'Xpander'), ('1985', 'Matrix-12\n/ Matrix-6'),
              ('1987', 'MATRIX-1000')]
    d = Drawing(CW, 62 * mm)
    y = 34 * mm
    d.add(Rect(0, y - 1.2, CW, 2.4, fillColor=FACE, strokeColor=None))
    step = (CW - 16) / (len(events) - 1)
    for i, (yr, name) in enumerate(events):
        x = 8 + i * step
        hi = i == len(events) - 1
        d.add(Circle(x, y, 5.5 if hi else 4, fillColor=BLUE if hi else colors.white, strokeColor=BLUE, strokeWidth=1.6))
        up = i % 2 == 0
        d.add(Line(x, y + (6 if up else -6), x, y + (16 if up else -16), strokeColor=colors.HexColor('#9aa3b2'), strokeWidth=0.7))
        d.add(String(x, y + (20 if up else -24), yr, fontName='Helvetica-Bold', fontSize=9, fillColor=BLUE, textAnchor='middle'))
        lines = name.split('\n')
        for k, ln in enumerate(lines):
            yy = y + (31 + 9 * (len(lines) - 1 - k) if up else -35 - 9 * k)
            d.add(String(x, yy, ln, fontName='Helvetica-Bold' if hi else 'Helvetica', fontSize=7.6,
                         fillColor=RED if hi else INK, textAnchor='middle'))
    return d


def flow():
    """Mod wheel -> Lever 2 -> matrix bus -> VCF Freq."""
    d = Drawing(CW, 34 * mm)
    boxes = [('MIDI keyboard', 'mod wheel / CC 1'), ('LEVER 2', 'Mod Wheel source'), ('MOD 1', 'amount +45'),
             ('VCF FREQ', 'destination')]
    bw, gap = 37 * mm, (CW - 4 * 37 * mm) / 3
    for i, (t, s) in enumerate(boxes):
        x = i * (bw + gap)
        d.add(Rect(x, 8 * mm, bw, 18 * mm, rx=6, ry=6, fillColor=FACE if i else BLUE, strokeColor=None))
        d.add(String(x + bw / 2, 19 * mm, t, fontName='Helvetica-Bold', fontSize=10.5, fillColor=colors.white, textAnchor='middle'))
        d.add(String(x + bw / 2, 13 * mm, s, fontName='Helvetica', fontSize=8, fillColor=colors.HexColor('#c9ced6'), textAnchor='middle'))
        if i < 3:
            ax = x + bw + 3
            d.add(Line(ax, 17 * mm, ax + gap - 9, 17 * mm, strokeColor=BLUE, strokeWidth=2))
            d.add(Polygon([ax + gap - 9, 17 * mm + 4, ax + gap - 3, 17 * mm, ax + gap - 9, 17 * mm - 4], fillColor=BLUE, strokeColor=None))
    d.add(String(CW / 2, 2 * mm, 'The movement is stored in the patch: it works with any keyboard that has a mod wheel.',
                 fontName='Helvetica-Oblique', fontSize=8, fillColor=GREY, textAnchor='middle'))
    return d


# ---------------------------------------------------------------- pages

def cover(c, d):
    c.saveState()
    c.setFillColor(FACE); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(BLUE); c.rect(0, H - 9 * mm, W, 9 * mm, fill=1, stroke=0)
    c.rect(0, 120 * mm, W, 1.2 * mm, fill=1, stroke=0)
    c.drawImage('tl_icon_white.png', W / 2 - 20 * mm, H - 88 * mm, 40 * mm, 46 * mm, mask='auto', preserveAspectRatio=True)
    c.drawImage('tl_wordmark_white.png', W / 2 - 55 * mm, H - 106 * mm, 110 * mm, 11 * mm, mask='auto', preserveAspectRatio=True)
    c.setFillColor(colors.white); c.setFont('Helvetica-Bold', 46)
    c.drawCentredString(W / 2, H - 142 * mm, 'UNIT 1000')
    c.setFont('Helvetica', 13); c.setFillColor(colors.HexColor('#c9ced6'))
    c.drawCentredString(W / 2, H - 153 * mm, 'Oberheim Matrix-1000 emulation with a full parameter editor')
    c.setFillColor(BLUE); c.setFont('Helvetica-Bold', 14)
    c.drawCentredString(W / 2, H - 166 * mm, 'USER MANUAL   \u00b7   VERSION ' + VERSION)
    c.setFillColor(colors.white); c.setFont('Helvetica-Bold', 12.5)
    c.drawCentredString(W / 2, 111.3 * mm, 'NEW: MUCH FASTER KNOBS, WITH NO AUDIBLE LAG')
    iw = W - 30 * mm
    c.drawImage('full.png', 15 * mm, 23.5 * mm, iw, iw * 565 / 1255)
    c.setFont('Helvetica', 8.5); c.setFillColor(colors.HexColor('#8d94a0'))
    c.drawCentredString(W / 2, 17 * mm, 'Sound engine: Lemus ob-poly-1000 (AGPL-3.0). Not affiliated with Oberheim.')
    c.drawCentredString(W / 2, 11 * mm, 'ticcoross@gmail.com   \u00b7   https://ticcoross.gumroad.com/')
    c.restoreState()


def normal(c, d):
    c.saveState()
    c.setFillColor(BLUE); c.rect(0, H - 5 * mm, W, 5 * mm, fill=1, stroke=0)
    c.setFillColor(FACE); c.rect(0, 0, W, 6 * mm, fill=1, stroke=0)
    c.setFont('Helvetica', 8); c.setFillColor(GREY)
    c.drawString(18 * mm, 10 * mm, f'UNIT 1000 {VERSION}  \u00b7  Transistor Labs  \u00b7  User Manual')
    c.drawRightString(W - 18 * mm, 10 * mm, str(d.page))
    c.restoreState()


story = []
story += chapter('Welcome',
    P('<b>UNIT 1000</b> brings back the Oberheim Matrix-1000, the rack module famous for its 1000 patches and for '
      'having no way to edit them from the front panel. Inside is the Lemus <b>ob-poly-1000</b> emulation: the '
      'Matrix-1000\u2019s real OS 1.11 firmware running on an emulated processor, with its six analog voices modelled '
      'from the schematics.'),
    P('UNIT 1000 adds what the original never had: an editing panel with every parameter of the patch as a knob or a '
      'selector, all automatable from your DAW. Every change goes into the unit exactly as a hardware editor would '
      'send it to a real Matrix-1000, so what you hear is the firmware\u2019s own sound. Unlike the real unit, it answers '
      '<b>at once</b>: turn any knob while you play and you hear it move.'),
    img('full.png'),
    box([P('The top half of the window is the Matrix-1000 itself: patch keys, display, VOLUME and POWER work as on the '
           'unit. The bottom half is the UNIT 1000 editor, which HIDE EDITOR folds away.', small)], title='At a glance'))

story += chapter('New in Version 1.1.5: No More Lag',
    P('<b>UNIT 1000 is now much faster.</b> In earlier versions, as on the original firmware, the sound froze while you '
      'turned a knob. Now every knob answers as you move it, with <b>no audible lag</b>.'),
    table([['', 'Version 1.1.4', 'Version 1.1.5'],
           ['Longest freeze in a one-second filter sweep', '1.24 seconds', '<b>0.026 seconds</b> (about 47 times shorter)'],
           ['Voices held by one VCF Freq move', '28 ms', '<b>3 ms</b>'],
           ['Voices held by one VCA 1 move', '127 ms', '<b>9 ms</b>']],
          [CW - 100 * mm, 35 * mm, 65 * mm]),
    P('\u2022 <b>Filter sweeps by hand</b>, from a MIDI controller or from automation now work.<br/>'
      '\u2022 <b>The sound is the same</b>: the original firmware and the same voices.<br/>'
      '\u2022 <b>ENV 1 Sustain and VCA 2 ENV 2</b>, two faulty parameters of the original firmware, now work.'),
    P('How it works: see Real-Time Knobs and Corrected Firmware Faults.', small))

story += chapter('New in Version 1.1.6',
    P('\u2022 <b>Corrected names.</b> In the Keys/Porta selectors of DCO 2 and the VCF, \u201cKeys\u201d and '
      '\u201cPorta\u201d were exchanged. In the envelopes\u2019 LFO Trig, the three names were wrong. Each name now says '
      'what the setting does. Your sounds and projects do not change.<br/>'
      '\u2022 <b>RANDOM: Keep it playable</b> now gives an audible sound nearly every time.<br/>'
      '\u2022 <b>This manual</b> now describes every control of the editor.'))

story += chapter('A Short History of Oberheim',
    P('Tom Oberheim founded Oberheim Electronics in Los Angeles in 1969. His first product was a ring modulator, which '
      'Chicago Musical Instruments sold under its Maestro brand as the RM-1A. In 1974 came the SEM (Synthesizer '
      'Expander Module), and soon after the Two Voice and Four Voice, among the first polyphonic synthesizers you could '
      'buy, built from several SEMs side by side.'),
    P('The 1977 OB-1 was the first fully programmable synthesizer. Then came the instruments that defined the big '
      'synth sound of the 1980s: the OB-X in 1979, the OB-Xa in 1980, the first with the famous blue lines on its '
      'panel, and the OB-8 in 1983. In the mid-1980s Oberheim moved to Curtis (CEM) chips and to the \u201cmatrix\u201d '
      'idea of patching any modulation source to any destination, with the Xpander, the Matrix-12 and the Matrix-6.'),
    timeline(),
    P('In the late 1980s the company changed hands and Gibson took over the Oberheim name. In 2019 Gibson returned '
      'the trademark to Tom Oberheim, and in 2022 his new Oberheim company released the OB-X8.', small))

story += chapter('The Matrix-1000',
    P('Launched in 1987-88, the Matrix-1000 put the sound of the Matrix-6 into a single rack unit (1U). It has the same '
      'voice: six voices, each with two digitally controlled oscillators (DCOs) and a resonant low-pass filter, all '
      'built around the Curtis CEM3396 \u201csynth on a chip\u201d.'),
    table([['Feature', 'Matrix-1000'],
           ['Voices', '6, monotimbral'],
           ['Oscillators', '2 DCOs per voice (pulse, saw/triangle wave, sync, noise)'],
           ['Filter', 'Resonant low-pass filter (inside the CEM3396), with filter FM'],
           ['Modulation', '3 envelopes, 2 LFOs, 2 ramps, tracking generator, 10-bus modulation matrix'],
           ['Memory', '1000 patches: 800 in ROM (200-999), 200 user patches (000-199), in 10 banks of 100'],
           ['Front panel', 'Number keys, a display and VOLUME: no editing controls'],
           ['Produced', '1987 to 1994']],
          [32 * mm, CW - 32 * mm]),
    P('Its 1000 sounds were compiled from patches submitted by Matrix owners around the world. Because the panel '
      'cannot edit sounds, owners used a computer editor or a Matrix-6 to make their own. That is exactly the gap '
      'UNIT 1000 fills.'))

story += chapter('System Requirements',
    table([['', 'Requirement'],
           ['macOS', 'macOS 12 Monterey or later, Apple Silicon or Intel (Universal binary)'],
           ['Windows', 'Windows 10 or 11, 64-bit'],
           ['Plugin formats', 'Audio Unit and VST3 (macOS), VST3 (Windows), plus a standalone app'],
           ['Host', 'Any AU or VST3 instrument host, e.g. Ableton Live 11 or later'],
           ['CPU', 'About 9 % of one core for a six-note chord at 48 kHz; a little more while a knob is moving'],
           ['MIDI', 'A MIDI keyboard or controller with a mod wheel is recommended for real-time control'],
           ['ROMs', 'The Matrix-1000 OS 1.11 and patch ROM images, which you must supply (see The ROMs)']],
          [32 * mm, CW - 32 * mm]))

story += chapter('Installation',
    P('<b>macOS:</b> double-click <i>UNIT-1000-' + VERSION + '-macOS.pkg</i> and follow the installer. It installs the '
      'Audio Unit, the VST3 and the standalone app. Click <b>Customize</b> to skip any of them.'),
    P('<b>Windows:</b> run <i>UNIT-1000-' + VERSION + '-Windows-Setup.exe</i>.'),
    P('Then rescan plug-ins in your DAW. In Ableton Live: <b>Settings \u2192 Plug-Ins</b>, hold <b>Option</b> '
      '(Alt on Windows) and click <b>Rescan</b>. UNIT 1000 appears under <b>Transistor Labs</b>.'),
    box([P('The installer is not notarised by Apple, so the first time you open it macOS says it cannot be opened. '
           'To open it:'),
         P('1. Click <b>Done</b> in the warning.<br/>2. Open <b>System Settings \u2192 Privacy &amp; Security</b>.'
           '<br/>3. Scroll down to the message about the installer and click <b>Open Anyway</b>.<br/>'
           '4. Enter your password and click <b>Open</b>.<br/>'
           'Or: right-click (Control-click) the .pkg in Finder and choose <b>Open</b>.')],
        colour=RED, bg=colors.HexColor('#fbeeee'), title='macOS security warning'))

story += chapter('The ROMs',
    P('UNIT 1000 does not simulate the Matrix-1000\u2019s behaviour from guesswork: it runs the unit\u2019s real '
      'firmware. That firmware, and the 800 factory sounds, live in two memory chips (ROMs) inside a real '
      'Matrix-1000. Their contents are copyrighted, so they are <b>not included</b>. You need your own images of them.'),
    table([['File', 'Size', 'What it is', ''],
           ['m1000_1.11.u804', '32 KB', 'Operating system, version 1.11 (chip U804)', 'Required'],
           ['m1000_c2db.u803', '64 KB', 'Patch ROM: patches 200-999 (chip U803)', 'Required'],
           ['m1000_banks01.syx', '54 KB', 'Factory patches 000-199 as a SysEx file', 'Optional']],
          [40 * mm, 16 * mm, CW - 80 * mm, 24 * mm], {0: mono}),
    P('UNIT 1000 recognises the files by their content (checksum), so the right file is found even if its name '
      'differs. The best source is your own Matrix-1000: a technician can read the two chips with an EPROM reader.', small),
    P('Where to put them', h2),
    table([['System', 'ROM folder'],
           ['macOS', '~/Library/Application Support/Lemus/ROMs'],
           ['Windows', '%APPDATA%\\Lemus\\ROMs']],
          [32 * mm, CW - 32 * mm], {1: mono}),
    P('1. Load UNIT 1000 in your DAW (or open the standalone app).<br/>'
      '2. Click <b>ROMs</b> in the top bar. The pop-up lists the files needed and whether each was found.<br/>'
      '3. Click <b>Show ROM folder</b>: the folder opens in Finder or Explorer.<br/>'
      '4. Copy your ROM files into it and reload the plugin.<br/>'
      'If you already use Lemus ob-poly-1000, UNIT 1000 shares its ROM folder and works straight away.'),
    P('The first time it starts on a computer, the unit calibrates itself, as the real one does. This takes a while '
      'once, and the result is kept for next time.', small))

story += chapter('ROM Disclaimer',
    box([P('The Matrix-1000 ROM images are copyrighted by their owners. UNIT 1000 does not include them, and '
           'Transistor Labs does not supply, sell, share or link to them, and will not answer requests for them.'),
         P('Only use ROM images you have the right to use, such as images read from a Matrix-1000 you own. Do not share '
           'ROM files with others. UNIT 1000 without ROMs shows \u201cNO ROMS\u201d and makes no sound.')],
        colour=RED, bg=colors.HexColor('#fbeeee'), title='We do not support ROM sharing'))

story += chapter('The Editor',
    img('panel1.png'),
    table([['Part', 'What it does'],
           ['Pages', 'DCO / VCF, ENVELOPES, LFO / MISC and MATRIX: the four groups of parameters. RANDOM: the randomizer. PRESETS: names, favourites, saving and SysEx'],
           ['Logo', 'Click the Transistor Labs logo to visit the Transistor Labs store'],
           ['Preset display', 'The name of the preset you loaded, with its arrow buttons to step through the PRESETS list from '
                              'any page'],
           ['ABOUT', 'Version, credits and links'],
           ['Version', 'The version number is shown next to the name'],
           ['Knobs', 'Drag up or down; double-click for the default. Signed amounts show their sign and fill from the '
                     'centre'],
           ['Selectors', 'Click to choose a setting from the list'],
           ['HIDE EDITOR', 'In the bar under the unit: shrinks the window to the unit\u2019s own panel. SHOW EDITOR '
                           'brings the editor back. Your DAW project remembers the choice']],
          [28 * mm, CW - 28 * mm]),
    img('hidden.png'),
    P('The window with the editor hidden.', small),
    P('<b>Editing works like the real unit:</b> changes go to the edit buffer. Your DAW project saves the whole unit, '
      'edits and memory included. To keep a sound in patches 000-199, store it as the Matrix-1000 owner\u2019s manual '
      'describes.', small))

AMT = '-63 to +63'
story += chapter('The Unit\u2019s Own Panel',
    img('face.png'),
    table([['Control', 'What it is for'],
           ['<b>Volume</b>', 'The output level. Drag up or down, hold Shift for fine steps, or use the mouse wheel. '
                             'Double-click for the start position'],
           ['<b>Display</b>', 'The number of the current patch, or the value of the function chosen with Select'],
           ['<b>0-9</b>', 'Type a patch number: three digits, 000 to 999. With Bank Lock on, two digits are enough'],
           ['<b>+ / -</b>', 'Next or previous patch, or change the value of the chosen function'],
           ['<b>Select</b>', 'Steps through the unit\u2019s functions. The red light shows which one: Patch, Channel (the MIDI '
                             'channel), Fine Tune, Units (for chaining several units), Data Dump (sends patches as SysEx) '
                             'and Ext Funct (extended functions)'],
           ['<b>Bank Lock</b>', 'Locks the first digit, so the number keys stay in the same bank of 100 patches'],
           ['<b>Enter</b>', 'Confirms a function that needs it'],
           ['<b>Power</b>', 'Switches the unit off and on, as the real one. Leave it on'],
           ['<b>HIDE EDITOR</b>', 'Shows only this panel. SHOW EDITOR brings the editor back'],
           ['<b>?</b>', 'Shows the computer keys that work the panel']],
          [32 * mm, CW - 32 * mm]))

story += chapter('How the Sound Is Made',
    P('Each of the six voices has two oscillators (<b>DCO 1</b> and <b>DCO 2</b>), mixed into a low-pass filter '
      '(<b>VCF</b>) and then two volume stages (<b>VCA 1</b> and <b>VCA 2</b>). Three envelopes, two LFOs, two ramps '
      'and your playing move those parts over time.'),
    table([['To change...', 'Go to'],
           ['The raw tone, the octave, the detune', 'DCO 1 and DCO 2 (DCO / VCF page)'],
           ['Bright or dark, resonance', 'VCF Freq and Resonance (DCO / VCF page)'],
           ['How the filter opens and closes on each note', 'ENV 1 (ENVELOPES page) and VCF ENV 1 Mod'],
           ['How the volume starts and ends', 'ENV 2 (ENVELOPES page)'],
           ['Vibrato, wobble, pulse width movement', 'LFO 1 and LFO 2 (LFO / MISC page)'],
           ['Glide, unison', 'Porta controls and Key Mode (LFO / MISC page)'],
           ['Anything moved by anything', 'The MATRIX page']],
          [75 * mm, CW - 75 * mm]),
    P('In the next chapters, amounts from -63 to +63 are <b>modulation amounts</b>: 0 does nothing, positive values push '
      'the parameter up, negative values push it down. All other knobs start at 0.'))

story += chapter('DCO / VCF Page: DCO 1',
    img('sec_dco1.png', 92 * mm),
    ref([['Freq', '0-63', 'Pitch, in semitones above the lowest. 12 steps are one octave.'],
         ['Shape', '0-63', 'Tone of the Wave: 0 is a bright sawtooth, turning gradually into a soft triangle at 63.'],
         ['PW', '0-63', 'Pulse width: 31 is a square wave, hollow and full. Towards either end the pulse gets thinner and '
                        'more nasal; at the very end it can go silent.'],
         ['Wave', 'list', '<b>Off</b>; <b>Pulse</b> (uses PW); <b>Wave</b> (uses Shape); <b>Both</b>.'],
         ['LFO 1 Mod', AMT, 'How much LFO 1 moves the pitch: vibrato when small, siren when large.'],
         ['PW LFO 2', AMT, 'How much LFO 2 moves the pulse width: the classic slow, chorus-like movement. Needs Pulse or Both.'],
         ['Sync', 'list', 'Forces DCO 1 to restart with DCO 2, for hard, metallic tones. <b>Off</b>, <b>Soft</b>, '
                          '<b>Medium</b>, <b>Hard</b>. Move DCO 1 Freq to hear it.'],
         ['Levers', 'list', 'What the wheels do to this pitch: <b>Bend</b> (pitch wheel), <b>Vibrato</b> (mod wheel), '
                            '<b>Both</b> or <b>Off</b>.'],
         ['Keys/Porta', 'list', '<b>Keys</b>: jumps from note to note. <b>Porta</b>: glides, with the Porta controls.'],
         ['Click', 'Off / On', 'Adds a short click at the start of each note, for a percussive attack.']]))

story += chapter('DCO / VCF Page: DCO 2',
    img('sec_dco2.png', 92 * mm),
    ref([['Freq', '0-63', 'Pitch in semitones. Set it 12 above or below DCO 1 for an octave, 7 for a fifth.'],
         ['Detune', AMT, 'Fine tuning against DCO 1. A few steps make the sound wide and warm; more makes it beat. The '
                         'main control for a fat sound.'],
         ['Shape', '0-63', 'As in DCO 1: 0 sawtooth, 63 triangle.'],
         ['PW', '0-63', 'As in DCO 1: 31 is a square wave.'],
         ['Wave', 'list', 'As in DCO 1, plus <b>Noise</b>, for wind, breath and percussion.'],
         ['LFO 1 Mod', AMT, 'How much LFO 1 moves the pitch of DCO 2.'],
         ['PW LFO 2', AMT, 'How much LFO 2 moves the pulse width of DCO 2.'],
         ['Mix', '0-63', 'Balance of the two oscillators: 0 is only DCO 2, 31 is equal, 63 is only DCO 1.'],
         ['Levers', 'list', 'What the wheels do to this pitch: Off, Bend, Vibrato, Both. Set it as in DCO 1, or only one '
                            'of them will bend.'],
         ['Keys/Porta', 'list', '<b>Keys</b>: follows the keyboard. <b>Porta</b>: follows it, gliding. <b>Off</b>: stays on '
                                'one pitch whatever key you play, for drones and effects.'],
         ['Click', 'Off / On', 'Adds a short click at the start of each note.']]))

story += chapter('DCO / VCF Page: VCF / VCA',
    img('sec_vcf.png', 92 * mm),
    ref([['Freq', '0-127', 'The filter\u2019s cutoff. Low is dark and muffled, high is bright and open. The knob to play with.'],
         ['Resonance', '0-63', 'Emphasises the sound around the cutoff: vocal and squelchy, whistling by itself near the top.'],
         ['ENV 1 Mod', AMT, 'How much ENV 1 opens (+) or closes (-) the filter on each note.'],
         ['Pressure', AMT, 'How much aftertouch opens or closes the filter.'],
         ['FM Amount', '0-63', 'DCO 1 shakes the filter at audio speed: rough, bell-like and metallic tones.'],
         ['FM ENV 3', AMT, 'How much ENV 3 changes the FM amount during the note.'],
         ['FM Pressure', AMT, 'How much aftertouch changes the FM amount.'],
         ['Keys/Porta', 'list', '<b>Keys</b>: the filter follows the keyboard, so high notes stay bright. <b>Porta</b>: the '
                                'same, gliding. <b>Off</b>: the same cutoff on every key.'],
         ['VCA 1', '0-63', 'The basic volume of the patch.'],
         ['VCA 1 Velocity', AMT, 'How much playing harder changes the volume. 0: every note is equally loud.'],
         ['VCA 2 ENV 2', AMT, 'How much ENV 2 opens the volume. Normally +63. At 0 or below the patch is silent, unless '
                              'the matrix opens VCA 2.'],
         ['Levers', 'list', 'What the wheels do to the cutoff: Off, Bend, Vibrato (a filter wobble), Both.']]))

story += chapter('ENVELOPES Page: ENV 1, ENV 2, ENV 3',
    img('sec_env1.png'),
    P('The three envelopes have the same controls. <b>ENV 1</b> is wired to the filter (VCF ENV 1 Mod), <b>ENV 2</b> to '
      'the volume (VCA 2 ENV 2) and <b>ENV 3</b> to the filter FM (FM ENV 3). All three can also drive anything '
      'through the matrix.'),
    envelope(),
    ref([['Delay', '0-63', 'Time to wait after the key before the envelope starts.'],
         ['Attack', '0-63', 'Time to rise to the top. 0 is immediate; high values fade in slowly.'],
         ['Decay', '0-63', 'Time to fall from the top to the Sustain level.'],
         ['Sustain', '0-63', 'The level held while the key is down.'],
         ['Release', '0-63', 'Time to fade out after you let the key go.'],
         ['Amp', '0-63', 'The overall height of the envelope.'],
         ['Velocity', AMT, 'How much playing harder raises (+) or lowers (-) that height.'],
         ['Trigger', 'list', 'When it starts. See the next chapter.'],
         ['Mode', 'list', 'How it runs. See the next chapter.'],
         ['LFO Trig', 'list', 'Lets LFO 1 start it. See the next chapter.']]))

story += chapter('ENVELOPES Page: Trigger, Mode and LFO Trig',
    table([['Trigger', 'What it does'],
           ['<b>Single</b>', 'Starts with a new note. In Unison, a key played while another is held does not start it again: '
                             'smooth legato lines.'],
           ['<b>Multi</b>', 'Every key starts it again, also in Unison with other keys held.'],
           ['<b>Single Reset, Multi Reset</b>', 'The same, but it always restarts from zero. Without Reset it continues '
                                                'from its present level.'],
           ['<b>Ext Single, Ext Multi</b> and their Resets', 'Wait for the original unit\u2019s external trigger. UNIT 1000 '
                                                             'has no such input, so the envelope never starts: on ENV 2, '
                                                             'the patch is silent.']],
          [48 * mm, CW - 48 * mm]),
    table([['Mode', 'What it does'],
           ['<b>Normal</b>', 'Holds the Sustain level until you let the key go.'],
           ['<b>DADR</b>', 'After the Decay it pauses briefly at the Sustain level, then goes to Release by itself, even '
                           'with the key held: plucked and struck sounds.'],
           ['<b>Free Run</b>', 'Runs through Attack and Decay to the end even if you only tap the key.'],
           ['<b>Both</b>', 'DADR and Free Run together: every note has the same shape, however long you hold it.']],
          [48 * mm, CW - 48 * mm]),
    table([['LFO Trig', 'What it does'],
           ['<b>Off</b>', 'Only the keys start the envelope. The normal setting.'],
           ['<b>Gated LFO 1</b>', 'While a key is held, LFO 1 starts the envelope once per cycle, for rhythmic, repeating '
                                  'sounds. The first note waits for the LFO.'],
           ['<b>LFO 1</b>', 'LFO 1 starts it all the time, with or without a key, and the keys start it too. On ENV 2 the '
                            'sound can repeat by itself.']],
          [48 * mm, CW - 48 * mm]))

LFO = [['Speed', '0-63', 'How fast it moves.'],
       ['Amp', '0-63', 'How strong it is. At 0 nothing connected to this LFO moves, unless its Ramp knob or the matrix '
                       'raises it.'],
       ['Wave', 'list', '<b>Triangle</b>: smooth, for vibrato. <b>Saw Up</b>, <b>Saw Down</b>: rising or falling. '
                        '<b>Square</b>: two levels, for trills. <b>Random</b>: a new level each cycle. <b>Noise</b>: '
                        'fast and irregular. <b>Sampled</b>: reads Sample Src once per cycle and holds it.']]
story += chapter('LFO / MISC Page: LFO 1 and LFO 2',
    P('LFOs are slow waves that move other controls. <b>LFO 1</b> is wired to the pitch of the oscillators (LFO 1 Mod) '
      'and <b>LFO 2</b> to their pulse width (PW LFO 2). Both can drive anything through the matrix.'),
    img('sec_lfo1.png', 74 * mm),
    ref(LFO + [
         ['Pressure (LFO 1)', AMT, 'How much aftertouch changes the speed of LFO 1.'],
         ['Keyboard (LFO 2)', AMT, 'How much the key you play changes the speed of LFO 2: faster on high notes, for example.'],
         ['Ramp 1 (LFO 1)<br/>Ramp 2 (LFO 2)', AMT, 'How much the ramp changes the strength of the LFO. Set Amp to 0 and '
                                                    'this to +63 for a vibrato that fades in after the note starts.'],
         ['Trigger', 'list', '<b>Off</b>: runs freely. <b>Single</b>: restarts with a new note, but not with legato notes in '
                             'Unison. <b>Multi</b>: restarts with every key. <b>External</b>: in UNIT 1000, the same as Off.'],
         ['Retrigger', '0-63', 'The point of the wave where it starts when Trigger restarts it.'],
         ['Lag', 'Off / On', 'An option of the original, meant to smooth the LFO\u2019s steps. In our tests it made no '
                             'difference with OS 1.11.'],
         ['Sample Src', 'list', 'What the Sampled wave reads. The same list as the matrix sources.']]))

story += chapter('LFO / MISC Page: Ramps, Portamento and Keys',
    img('sec_misc.png', 112 * mm),
    ref([['Ramp 1 / 2 Rate', '0-63', 'A ramp rises once from nothing to full after a note starts. The rate is how long it '
                                     'takes: 0 is immediate, high values are slow.'],
         ['Ramp 1 / 2 Trigger', 'list', '<b>Single</b>: starts with a new note, but not with legato notes in Unison. '
                                        '<b>Multi</b>: with every key. <b>Ext Single, Ext Gated</b>: wait for an external '
                                        'trigger, which UNIT 1000 does not have.'],
         ['Key Mode', 'list', 'How the six voices are shared out. See the next chapter.'],
         ['Porta Rate', '0-63', 'Glide time between notes: 0 is none, high values are slow. You hear it on the parts whose '
                                'Keys/Porta is set to Porta.'],
         ['Porta Velocity', AMT, 'How playing harder changes the glide: positive makes it slower, negative faster.'],
         ['Porta Mode', 'list', '<b>Const Speed</b>: large jumps take longer. <b>Const Time</b>: every jump takes the same '
                                'time. <b>Exponential</b>: starts fast and slows down as it arrives.'],
         ['Legato', 'Off / On', 'On: glides only when you play a key before letting the last one go. Off: always glides.']]))

story += chapter('LFO / MISC Page: Key Mode and Unison',
    table([['Key Mode', 'What it does'],
           ['<b>Reassign</b>', 'The normal mode. A key you play again returns to the voice it had.'],
           ['<b>Rotate</b>', 'Every new note takes the next voice in turn, so long releases overlap naturally.'],
           ['<b>Unison</b>', 'All six voices play one key: a single, very fat and much louder note. With several keys held '
                             'you hear the lowest. Turn the volume down first.'],
           ['<b>Reassign Rob</b>', 'A variant of Reassign in the original. In our tests with OS 1.11 it behaved the same.']],
          [36 * mm, CW - 36 * mm]),
    box([P('For a big unison lead: Key Mode = <b>Unison</b>, DCO 2 <b>Detune</b> around +5, Keys/Porta = <b>Porta</b> on '
           'both DCOs, <b>Porta Rate</b> around 20 and <b>Legato</b> On.', small),
         P('Key Mode is stored in each patch: loading another patch brings back that patch\u2019s own mode.', small)],
        title='Recipe'))

story += chapter('LFO / MISC Page: The Tracking Generator',
    P('The tracking generator bends the response of any source. It reads the source, reshapes it with five points and '
      'offers the result in the matrix as the source <b>Tracking</b>.'),
    ref([['Track Source', 'list', 'What it reads: for example Keyboard, Velocity or Pressure.'],
         ['Track Point 1', '0-63', 'The output when the source is at its lowest.'],
         ['Track Point 2', '0-63', 'The output a quarter of the way up.'],
         ['Track Point 3', '0-63', 'The output in the middle.'],
         ['Track Point 4', '0-63', 'The output three quarters of the way up.'],
         ['Track Point 5', '0-63', 'The output when the source is at its highest.']]),
    P('0, 15, 31, 47, 63 changes nothing: what goes in comes out. 0, 0, 0, 31, 63 reacts only to the top half, for '
      'example only to hard notes. 63, 47, 31, 15, 0 turns it upside down.'))

story += chapter('MATRIX Page: The Controls',
    img('panel4.png'),
    P('The heart of the Matrix-1000: ten connections, MOD 1 to MOD 10. Each one lets a <b>source</b> move a '
      '<b>destination</b>. Several can move the same destination: their effects add up.'),
    ref([['Source', 'list', 'What makes the movement. Off frees the connection.'],
         ['Amount', AMT, 'How much, and in which direction. 0 does nothing.'],
         ['Destination', 'list', 'What is moved. Off frees the connection.']]),
    P('Examples', h2),
    table([['Source', 'Amount', 'Destination', 'Result'],
           ['Lever 2 (Mod Wheel)', '+45', 'VCF Freq', 'The mod wheel opens the filter'],
           ['Velocity', '+30', 'VCF Freq', 'Harder notes are brighter'],
           ['LFO 2', '+20', 'VCF Freq', 'Slow filter wobble'],
           ['Pressure', '+40', 'LFO 1 Amp', 'Aftertouch adds vibrato'],
           ['Keyboard', '-30', 'ENV 2 Decay', 'High notes die away sooner, as on a piano']],
          [42 * mm, 20 * mm, 36 * mm, CW - 98 * mm]))

story += chapter('MATRIX Page: The Sources',
    table([['Source', 'What it is'],
           ['<b>ENV 1, ENV 2, ENV 3</b>', 'The three envelopes'],
           ['<b>LFO 1, LFO 2</b>', 'The two LFOs'],
           ['<b>Vibrato</b>', 'The unit\u2019s own vibrato, which the mod wheel brings in'],
           ['<b>Ramp 1, Ramp 2</b>', 'The two ramps: a single rise after the note starts'],
           ['<b>Keyboard</b>', 'The key you play: higher keys give more'],
           ['<b>Portamento</b>', 'The key you play, gliding with the Porta controls'],
           ['<b>Tracking</b>', 'The output of the tracking generator'],
           ['<b>Kbd Gate</b>', 'On while a key is held, off when you let go'],
           ['<b>Velocity</b>', 'How hard you play'],
           ['<b>Rel Velocity</b>', 'How fast you let the key go, on keyboards that send it'],
           ['<b>Pressure (Aftertouch)</b>', 'How hard you press a key you are holding'],
           ['<b>Pedal 1</b>', 'Foot pedal (MIDI CC 4)'],
           ['<b>Pedal 2</b>', 'Sustain pedal (MIDI CC 64)'],
           ['<b>Lever 1 (Bend)</b>', 'Pitch bend wheel'],
           ['<b>Lever 2 (Mod Wheel)</b>', 'Mod wheel (MIDI CC 1)'],
           ['<b>Lever 3</b>', 'Breath controller (MIDI CC 2)']],
          [50 * mm, CW - 50 * mm]))

story += chapter('MATRIX Page: The Destinations',
    table([['Destination', 'What it moves'],
           ['<b>DCO 1 Freq, DCO 2 Freq</b>', 'The pitch of each oscillator'],
           ['<b>DCO 1 PW, DCO 2 PW</b>', 'The pulse width'],
           ['<b>DCO 1 Shape, DCO 2 Shape</b>', 'The wave, between sawtooth and triangle'],
           ['<b>Mix</b>', 'The balance of the oscillators: up is more DCO 1, down more DCO 2'],
           ['<b>VCF FM</b>', 'The FM amount of the filter'],
           ['<b>VCF Freq, VCF Res</b>', 'The filter\u2019s cutoff and resonance'],
           ['<b>VCA 1, VCA 2</b>', 'The two volume stages'],
           ['<b>ENV 1, 2, 3 Delay, Attack, Decay, Release</b>', 'The times of each envelope'],
           ['<b>ENV 1, 2, 3 Amp</b>', 'The height of each envelope'],
           ['<b>LFO 1, LFO 2 Speed</b>', 'How fast each LFO moves'],
           ['<b>LFO 1, LFO 2 Amp</b>', 'How strong each LFO is'],
           ['<b>Porta Time</b>', 'The glide time']],
          [62 * mm, CW - 62 * mm]))

story += chapter('Random',
    img('panel5.png'),
    P('The RANDOM page creates new sounds, or variations of the current one, with one click.'),
    table([['Control', 'What it does'],
           ['What to randomize', 'Choose which parts of the patch change: DCO 1, DCO 2, VCF / VCA, Envelopes, LFOs, '
                                 'Matrix and Ramps / Porta (ramps, portamento and tracking). Parts switched off stay '
                                 'as they are'],
           ['Amount', 'How far the sound moves. Low values make a variation of the current sound; 100 % makes a '
                      'completely new patch'],
           ['Keep it playable', 'On by default. Keeps nearly every result audible and usable: the volume open, a volume '
                                'envelope that sounds and ends, the filter not closed, at least one oscillator '
                                'on and no extreme portamento. Off: anything can happen, silence included'],
           ['RANDOMIZE', 'Rolls a new sound. The knobs on the other pages move to the new values'],
           ['UNDO', 'Returns to the sound before the last roll']],
          [32 * mm, CW - 32 * mm]),
    box([P('Key mode and legato are never randomized: they change how the unit plays, not how it sounds. A roll sends '
           'the new values to the unit in one quick burst, so the new sound arrives in well under a second. Like any '
           'edit, a random sound lives in the edit buffer: your DAW project saves it.', small)],
        title='Good to know'))

story += chapter('Presets',
    img('panel6.png'),
    P('The Matrix-1000 stores an 8-character name in every patch, but has no screen to show it. The PRESETS page '
      'shows those names, and adds your own library of presets with long names, categories and favourites.'),
    table([['Part', 'What it does'],
           ['ALL / UNIT / MY PRESETS / FAVOURITES', 'Which presets the list shows. UNIT: the unit\u2019s 1000 patches '
                                                   '(000-199 its memory, 200-999 its ROM). MY PRESETS: the ones you saved or imported'],
           ['Search', 'Finds presets by name, category or patch number'],
           ['Star', 'Click the star in the list (or FAVOURITE) to mark a favourite'],
           ['Click a preset', 'Loads it; the knobs follow. For a unit patch, or one of My presets identical to one, the '
                              'unit\u2019s display shows its number too'],
           ['Preset name / 8 CHARS', 'The long name for your library, and the 8-character name stored inside the patch '
                                     '(what a Matrix-6 would show)'],
           ['SAVE AS NEW', 'Saves the sound you hear to My presets, with the name, category and favourite set above'],
           ['OVERWRITE / APPLY / DELETE', 'Replace the selected preset with the sound you hear, change its name, '
                                          'category or favourite, or remove it (click twice to confirm)'],
           ['STORE TO UNIT', 'Stores the sound you hear into the unit\u2019s memory, slot 000-199 (click twice to '
                             'confirm). Your DAW project saves the unit\u2019s memory'],
           ['LOAD SYSEX', 'Imports a .syx file of Matrix-1000 or Matrix-6 single patches into My presets'],
           ['EXPORT SYX', 'Saves the sound you hear as a .syx file that also loads into a real Matrix-1000 or Matrix-6'],
           ['SCAN UNIT', 'Reads the names of the unit\u2019s 1000 patches again (after storing patches from elsewhere)'],
           ['READ PATCH', 'Reads the patch in the edit buffer into the knobs']],
          [44 * mm, CW - 44 * mm]),
    box([P('The first time you open PRESETS, UNIT 1000 reads the names of the unit\u2019s 1000 patches. It does this '
           'on a hidden copy of the unit, so the sound you play is not interrupted, and keeps the result on your '
           'computer. My presets are .syx files in the Transistor Labs folder: on macOS '
           '<font name="Courier">~/Library/Application Support/Transistor Labs/UNIT 1000/Presets</font>, on Windows '
           '<font name="Courier">%APPDATA%\\Transistor Labs\\UNIT 1000\\Presets</font>.', small),
         P('Thousands of free Matrix-6 and Matrix-1000 patches are available online as .syx files: LOAD SYSEX brings '
           'them in with their names.', small)],
        title='Good to know'))

story += chapter('Real-Time Knobs: No Audible Lag',
    P('On a real Matrix-1000, changing a parameter from a computer is slow. The unit\u2019s processor rebuilds part of '
      'the program that plays the voices after every change, and the sound stands still until it finishes. That is why '
      'smooth filter sweeps from an editor were never practical.'),
    P('UNIT 1000 runs the same firmware, but its emulated processor works <b>16 times faster</b> for the short moment it '
      'handles a knob move, then returns to its normal speed. Notes, envelopes and LFOs keep their original timing, and '
      'the sound is unchanged.'),
    table([['Knob move', 'Original speed', 'UNIT 1000'],
           ['VCF Freq: voices held for', '28 ms', '3 ms'],
           ['VCA 1: voices held for', '127 ms', '9 ms'],
           ['One-second VCF Freq sweep: longest wait of the filter', '1.24 seconds', '0.026 seconds']],
          [CW - 70 * mm, 35 * mm, 35 * mm]),
    P('The knobs are ready to <b>play</b>: sweep VCF Freq by hand, map any knob to a MIDI controller, or automate it. '
      'The unit refreshes its filter about 60 times a second, as the original does, so a very fast sweep can have '
      'slight steps.'),
    P('Figures measured with the emulated OS 1.11 firmware. \u201cOriginal speed\u201d is the same firmware without the '
      'speed-up, with the editor of version 1.1.4.', small))

story += chapter('Corrected Firmware Faults',
    P('The original OS 1.11 has two faults that appear when a parameter is edited from outside. UNIT 1000 corrects '
      'both:'),
    table([['Parameter', 'In the original OS 1.11', 'In UNIT 1000'],
           ['ENV 1 Sustain', 'The edit changed ENV 2 Amp instead', 'Changes ENV 1 Sustain'],
           ['VCA 2 ENV 2', 'Setting it to 0 could crash the unit',
            'Works at every value']],
          [32 * mm, (CW - 32 * mm) * 0.58, (CW - 32 * mm) * 0.42]),
    P('The corrections are made only in the computer\u2019s memory while the plugin runs. Your ROM files are never '
      'changed.'),
    box([P('In projects made with version 1.1.4 or earlier, automation of ENV 1 Sustain was really moving ENV 2 Amp. '
           'It now moves the sustain, so those parts may sound different.', small)], title='Older projects'))

story += chapter('Playing with Controllers',
    P('The Matrix-1000\u2019s own way to play a sound is the <b>modulation matrix</b>: performance controllers (the '
      'levers, pedals, pressure and velocity) move the sound without changing the patch. Use it when the movement '
      'should be part of the patch, or follow each key you play; use the knobs for everything else.'),
    flow(),
    P('Example: a filter sweep from the mod wheel', h2),
    P('1. Set <b>VCF Freq</b> (DCO / VCF page) to where the sweep should start, for example 30.<br/>'
      '2. On the MATRIX page, pick a free bus: <b>Source</b> = Lever 2 (the mod wheel), <b>Destination</b> = VCF Freq.'
      '<br/>3. Set the <b>Amount</b>: positive opens the filter as you push the wheel, negative closes it.<br/>'
      '4. Move the mod wheel, or record or draw it in your DAW.'),
    img('panel8.png'),
    box([P('In the source list, <b>Lever 1 (Bend)</b> is the pitch bend wheel and <b>Lever 2 (Mod Wheel)</b> the mod wheel; <b>Pressure (Aftertouch)</b> is aftertouch. <b>Pedal 1/2</b>, <b>Lever 3</b> and '
           '<b>Pressure</b> (aftertouch) work the same way. If the mod wheel also makes vibrato, set the DCOs\u2019 '
           '<b>Levers</b> to Off or Bend.', small),
         P('<b>In Ableton Live:</b> in a MIDI clip, open the envelope box, choose <b>MIDI Ctrl \u2192 1 Modulation</b> '
           'and draw the sweep. You can also map a knob on your controller to CC 1.', small)],
        title='Tips'))

story += chapter('Automation',
    P('Every knob and selector is a plugin parameter with a clear name (for example \u201cVCF Freq\u201d or '
      '\u201cMod 3 Amount\u201d). In Ableton Live, click <b>Configure</b> in the device title bar, then move a control '
      'to add it. You can then automate it, map it to MIDI or reach it from Push. Every knob '
      'can be automated in real time, sweeps included.'),
    P('Patch changes from program change messages, the panel\u2019s keys and Bank Lock work as on the unit. The knobs '
      'follow a moment later.'))

story += chapter('Credits and License',
    P('UNIT 1000 is made by <b>Transistor Labs</b>.<br/>Contact: ticcoross@gmail.com<br/>Store: '
      'https://ticcoross.gumroad.com/'),
    P('The sound engine is <b>Lemus ob-poly-1000</b> by lemus-dev (https://github.com/lemus-dev/lemus), licensed '
      'under the GNU Affero General Public License v3. UNIT 1000 is released under the same license. Its full source '
      'is at https://github.com/Spunkmeyer77/lemus.'),
    P('Oberheim and Matrix-1000 are trademarks of their respective owners, used only to describe what is emulated. '
      'UNIT 1000 and Transistor Labs are not affiliated with or endorsed by Oberheim or Gibson. ROM images are not '
      'included and not supplied.', small))

out = f'UNIT 1000 {VERSION} Manual.pdf'
d = BaseDocTemplate(out, pagesize=A4, title=f'UNIT 1000 {VERSION} User Manual', author='Transistor Labs')
fr = Frame(18 * mm, 18 * mm, CW, H - 36 * mm, id='f')
d.addPageTemplates([PageTemplate('cover', [fr], onPage=cover), PageTemplate('normal', [fr], onPage=normal)])
d.build([NextPageTemplate('normal'), PageBreak()] + story)
print(out)
