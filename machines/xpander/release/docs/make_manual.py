"""make_manual.py VERSION PICTURES OUT.pdf: UNIT XP's user manual. PICTURES: window.png and page0-6.png
(xpanderunittest DIR), icon.png and word.png (the logos). What it says of times, ranges and modes was
measured on the running firmware; the rest is from Oberheim's owner's manual."""
import sys
from PIL import Image
from reportlab.graphics.shapes import Circle, Drawing, Line, Polygon, PolyLine, Rect, String
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import (BaseDocTemplate, Flowable, Frame, Image as RLImage, KeepTogether, NextPageTemplate, PageBreak,
                                PageTemplate, Paragraph, Spacer, Table, TableStyle)
from reportlab.platypus.tableofcontents import TableOfContents

VERSION, PICS, OUT = sys.argv[1:4]
BLUE, FACE, INK, GREY, RED, LIGHT, GREEN = map(colors.HexColor, ('#526291', '#1f1f21', '#1c1e23', '#5b616c', '#c2363a', '#eef0f6', '#7d8a4c'))
W, H = A4
CW = W - 36 * mm
body = ParagraphStyle('b', fontName='Helvetica', fontSize=11, leading=15, spaceAfter=6, textColor=INK)
h1 = ParagraphStyle('h1', fontName='Helvetica-Bold', fontSize=18, leading=22, spaceAfter=6, textColor=INK)
h2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=12.5, leading=16, spaceBefore=5, spaceAfter=4, textColor=BLUE)
cell = ParagraphStyle('c', fontName='Helvetica', fontSize=10, leading=12.6, textColor=INK)
cellh = ParagraphStyle('ch', parent=cell, fontName='Helvetica-Bold', textColor=colors.white)
cellb = ParagraphStyle('cb', parent=cell, fontName='Helvetica-Bold')
toc1 = ParagraphStyle('t', fontName='Helvetica', fontSize=11, leading=17.5, textColor=INK)
P = lambda t, s=body: Paragraph(t, s)


class Rule(Flowable):
    def wrap(self, aw, ah): return aw, 6
    def draw(self):
        self.canv.setFillColor(BLUE); self.canv.rect(0, 2, 40 * mm, 2.2, fill=1, stroke=0)


def box(title, *items, colour=BLUE, bg=LIGHT):
    t = Table([[[P(f'<b>{title}</b>', ParagraphStyle('bt', parent=body, textColor=colour))] + [P(i) if isinstance(i, str) else i for i in items]]], colWidths=[CW])
    t.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, -1), bg), ('LINEBEFORE', (0, 0), (0, -1), 3, colour), ('LEFTPADDING', (0, 0), (-1, -1), 10),
                           ('RIGHTPADDING', (0, 0), (-1, -1), 10), ('TOPPADDING', (0, 0), (-1, -1), 6), ('BOTTOMPADDING', (0, 0), (-1, -1), 3)]))
    return t


def table(rows, first=34 * mm, widths=None):
    widths = widths or [first] + [(CW - first) / (len(rows[0]) - 1)] * (len(rows[0]) - 1)
    t = Table([[P(str(x), cellh if r == 0 else cellb if c == 0 else cell) for c, x in enumerate(row)] for r, row in enumerate(rows)], colWidths=widths, repeatRows=1)
    t.setStyle(TableStyle([('BACKGROUND', (0, 0), (-1, 0), BLUE), ('ROWBACKGROUNDS', (0, 1), (-1, -1), [colors.white, colors.HexColor('#f3f4f6')]),
                           ('GRID', (0, 0), (-1, -1), 0.3, colors.HexColor('#d6d9de')), ('VALIGN', (0, 0), (-1, -1), 'TOP'),
                           ('TOPPADDING', (0, 0), (-1, -1), 3), ('BOTTOMPADDING', (0, 0), (-1, -1), 4)]))
    return t


def img(name, crop=None, width=CW):
    im = Image.open(f'{PICS}/{name}.png').convert('RGB')
    if crop:
        k = im.width / 1514
        im = im.crop([round(v * k) for v in crop])
        name = f'/tmp/manual-{name}-{crop[0]}-{crop[1]}.png'
        im.save(name)
    else:
        name = f'{PICS}/{name}.png'
    r = RLImage(name, width, width * im.height / im.width)
    r.hAlign = 'CENTER'
    return r


def steps(*items): return P('<br/>'.join(f'<b>{i}.</b> {t}' for i, t in enumerate(items, 1)))


def chapter(title, *items):
    # A chapter never breaks across pages: it moves whole to the next one if it doesn't fit.
    out = [P(title, h1), Rule(), Spacer(1, 3)]
    for it in items:
        out.append(P(it) if isinstance(it, str) else it)
        if isinstance(it, (RLImage, Table, Drawing)):
            out.append(Spacer(1, 7))
    return KeepTogether(out + [Spacer(1, 12)])


# ---------------------------------------------------------------- drawings

def text(d, x, y, t, size=8.5, colour=INK, bold=False, anchor='middle'):
    d.add(String(x, y, t, fontName='Helvetica-Bold' if bold else 'Helvetica', fontSize=size, fillColor=colour, textAnchor=anchor))


def arrow(d, x1, y1, x2, y2, colour=BLUE):
    d.add(Line(x1, y1, x2, y2, strokeColor=colour, strokeWidth=1.6))
    if x2 > x1: d.add(Polygon([x2 - 5, y2 - 3.5, x2, y2, x2 - 5, y2 + 3.5], fillColor=colour, strokeColor=None))
    else: d.add(Polygon([x2 - 3.5, y2 - 5, x2, y2, x2 + 3.5, y2 - 5], fillColor=colour, strokeColor=None))


def flow():
    d = Drawing(CW, 50 * mm)
    names = [('VCO 1 + VCO 2', 'the raw sound'), ('VCF', 'shapes the tone'), ('VCA 1, VCA 2', 'set the loudness'), ('PAN', 'left to right')]
    bw = 34 * mm; gap = (CW - 4 * bw) / 3
    for i, (a, b) in enumerate(names):
        x = i * (bw + gap)
        d.add(Rect(x, 30 * mm, bw, 15 * mm, rx=4, ry=4, fillColor=FACE, strokeColor=None))
        text(d, x + bw / 2, 38 * mm, a, 10, colors.white, True); text(d, x + bw / 2, 33 * mm, b, 8, colors.HexColor('#c9ced6'))
        if i < 3: arrow(d, x + bw + 2, 37.5 * mm, x + bw + gap - 2, 37.5 * mm)
    d.add(Rect(0, 4 * mm, CW, 15 * mm, rx=4, ry=4, fillColor=LIGHT, strokeColor=BLUE))
    text(d, CW / 2, 12.5 * mm, 'MATRIX: connects what moves to what it moves', 10, BLUE, True)
    text(d, CW / 2, 7 * mm, 'envelopes, LFOs, ramps, tracks, keyboard, velocity, bend, mod wheel, aftertouch', 8.5, GREY)
    for i in range(4 - 1):
        x = i * (bw + gap) + bw / 2
        d.add(Line(x, 19 * mm, x, 29 * mm, strokeColor=GREEN, strokeWidth=1.6))
        d.add(Polygon([x - 3.5, 29 * mm - 4, x, 29.6 * mm, x + 3.5, 29 * mm - 4], fillColor=GREEN, strokeColor=None))
    return d


def curve(d, x, y, w, h, pts, title, sub=''):
    d.add(Rect(x, y, w, h, fillColor=colors.white, strokeColor=colors.HexColor('#c9ced6')))
    n = len(pts) - 1
    xy = []
    for i, p in enumerate(pts): xy += [x + 6 + (w - 12) * i / n, y + 5 + (h - 10) * p / 63]
    d.add(PolyLine(xy, strokeColor=BLUE, strokeWidth=2))
    for i in range(0, len(xy), 2): d.add(Circle(xy[i], xy[i + 1], 2.4, fillColor=GREEN, strokeColor=None))
    text(d, x + w / 2, y - 11, title, 9, INK, True)
    if sub: text(d, x + w / 2, y - 21, sub, 8, GREY)


def tracks():
    d = Drawing(CW, 38 * mm); w = 38 * mm; g = (CW - 4 * w) / 3
    for i, (p, t, s) in enumerate([((0, 15, 31, 47, 63), 'Unchanged', '0 15 31 47 63'), ((63, 47, 31, 15, 0), 'Upside down', '63 47 31 15 0'),
                                   ((0, 0, 0, 0, 63), 'Only at the end', '0 0 0 0 63'), ((63, 31, 0, 31, 63), 'Low and high ends', '63 31 0 31 63')]):
        curve(d, i * (w + g), 10 * mm, w, 26 * mm, p, t, s)
    return d


def envelope():
    d = Drawing(CW, 44 * mm); b, t = 11 * mm, 38 * mm
    xs = [0, 22, 52, 82, 125, 160]; k = CW / 160
    pts = [(0, b), (xs[1], b), (xs[2], t), (xs[3], b + (t - b) * .55), (xs[4], b + (t - b) * .55), (xs[5], b)]
    d.add(PolyLine([v for p in pts for v in (p[0] * k, p[1])], strokeColor=BLUE, strokeWidth=2.4))
    for i, n in enumerate(['DELAY', 'ATTACK', 'DECAY', 'SUSTAIN', 'RELEASE']):
        text(d, (xs[i] + xs[i + 1]) / 2 * k, 5 * mm, n, 9, INK, True)
        d.add(Line(xs[i + 1] * k, b - 4, xs[i + 1] * k, t, strokeColor=colors.HexColor('#c9ced6'), strokeWidth=.7))
    text(d, 2, t + 3, 'key down', 8, GREY, anchor='start'); text(d, xs[4] * k, t + 3, 'key up', 8, GREY)
    return d


def ramp():
    d = Drawing(CW, 34 * mm); b, t = 9 * mm, 29 * mm
    import math
    x0, x1, x2 = 8, CW * .45, CW - 8
    d.add(PolyLine([x0, b, x1, t, x2, t], strokeColor=GREEN, strokeWidth=2.2))
    p = []
    for i in range(500):
        x = x0 + (x2 - x0) * i / 499; a = min(1, (x - x0) / (x1 - x0)); p += [x, (b + t) / 2 + math.sin(i / 7) * (t - b) / 2 * a * .85]
    d.add(PolyLine(p, strokeColor=BLUE, strokeWidth=1.2))
    text(d, x0, 3 * mm, 'note starts', 8.5, GREY, anchor='start'); text(d, x1, 3 * mm, 'TIME reached: full vibrato', 8.5, GREY)
    text(d, x1 + 30, t + 4, 'ramp', 9, GREEN, True)
    return d


# ---------------------------------------------------------------- pages

def cover(c, d):
    c.setFillColor(FACE); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(BLUE); c.rect(0, H - 9 * mm, W, 9 * mm, fill=1, stroke=0)
    c.drawImage(PICS + '/icon.png', W / 2 - 18 * mm, H - 66 * mm, 36 * mm, 42 * mm, mask='auto', preserveAspectRatio=True)
    c.drawImage(PICS + '/word.png', W / 2 - 52 * mm, H - 83 * mm, 104 * mm, 11 * mm, mask='auto', preserveAspectRatio=True)
    c.setFillColor(colors.white); c.setFont('Helvetica-Bold', 48); c.drawCentredString(W / 2, H - 113 * mm, 'UNIT XP')
    c.setFillColor(colors.HexColor('#c9ced6')); c.setFont('Helvetica', 13)
    c.drawCentredString(W / 2, H - 123 * mm, 'Oberheim Xpander emulation with a full parameter editor')
    c.setFillColor(colors.HexColor('#b4bb8c')); c.setFont('Helvetica-Bold', 14)
    c.drawCentredString(W / 2, H - 135 * mm, 'USER MANUAL   \u00b7   VERSION ' + VERSION.upper())
    w = W - 24 * mm; c.drawImage(PICS + '/window.png', 12 * mm, 26 * mm, w, w * 1055 / 1514)
    c.setFillColor(colors.HexColor('#8d94a0')); c.setFont('Helvetica', 9)
    c.drawCentredString(W / 2, 17 * mm, 'Sound engine: Lemus ob-poly-xp (AGPL-3.0). Not affiliated with Oberheim.')
    c.drawCentredString(W / 2, 11 * mm, 'ticcoross@gmail.com   \u00b7   https://ticcoross.gumroad.com/')


def page(c, d):
    c.setFillColor(BLUE); c.rect(0, H - 5 * mm, W, 5 * mm, fill=1, stroke=0)
    c.setFillColor(GREY); c.setFont('Helvetica', 8.5)
    c.drawString(18 * mm, 10 * mm, f'UNIT XP {VERSION}  \u00b7  Transistor Labs  \u00b7  User Manual')
    c.drawRightString(W - 18 * mm, 10 * mm, str(d.page))


class Doc(BaseDocTemplate):
    def afterFlowable(self, f):
        if isinstance(f, Paragraph) and f.style.name == 'h1' and f.text != 'Contents':
            self.canv.bookmarkPage(f.text); self.canv.addOutlineEntry(f.getPlainText(), f.text)
            self.notify('TOCEntry', (0, f.text, self.page, f.text))


toc = TableOfContents(); toc.levelStyles = [toc1]; toc.dotsMinLevel = 0
story = [NextPageTemplate('normal'), PageBreak(), P('Contents', h1), Rule(), Spacer(1, 6), toc, PageBreak()]
add = lambda *a: story.append(chapter(*a))

add('Welcome',
    '<b>UNIT XP</b> is the Oberheim Xpander, the six-voice analog synthesizer of 1984, with every one of its functions laid out in front of '
    'you. The sound engine is Lemus <b>ob-poly-xp</b>: the Xpander\u2019s own software running on emulated processors, with its analog voices '
    'modelled from the service manual.',
    'On the real unit you edit six knobs at a time, page by page. UNIT XP adds an editor with all 187 parameters of a patch, the full '
    'modulation matrix, presets, a randomizer and MIDI learn. Each change goes into the unit the way Oberheim meant it to be edited from outside.',
    img('window'),
    box('The two panels', 'Above, the Xpander itself, with its buttons and displays. Below, the editor. Either can be hidden: see <b>The window</b>.'))
add('System Requirements', table([
    ['', 'What you need'], ['Mac', 'macOS 11 or later (macOS 12 Monterey included), Apple Silicon or Intel'], ['Windows', 'Windows 10 or 11, 64-bit'],
    ['Formats', 'Mac: Audio Unit, VST3 and a standalone app. Windows: VST3 and a standalone app'],
    ['Host', 'Any AU or VST3 instrument host, such as Ableton Live'],
    ['Processor', 'A recent one: every circuit is computed. Six held voices take about a quarter of one core on a very fast Mac, more on older ones'],
    ['ROMs', 'Your own images of the Xpander\u2019s six ROM chips. They are not included']]))
add('Installation',
    P('Mac', h2), steps('Quit your DAW.', f'Open the installer, <b>UNIT-XP-{VERSION.split()[0]}-macOS.pkg</b>, and follow it.', 'Open your DAW and rescan plugins. UNIT XP is under <b>Transistor Labs</b>.'),
    box('The macOS security warning', 'The installer is not notarised by Apple, so macOS warns that it can\u2019t check it. This is expected. To open it:',
        steps('Right-click (or Control-click) the .pkg file and choose <b>Open</b>, then <b>Open</b> again.',
              'If macOS still refuses, go to <b>System Preferences \u2192 Security &amp; Privacy \u2192 General</b> (from macOS 13: <b>System Settings \u2192 Privacy &amp; Security</b>) and click <b>Open Anyway</b>.'), colour=RED, bg=colors.HexColor('#fbeeee')),
    P('Windows', h2), steps(f'Close your DAW and run <b>UNIT-XP-{VERSION.split()[0]}-Windows-Setup.exe</b>.', 'If SmartScreen appears, click <b>More info</b>, then <b>Run anyway</b>.', 'Rescan plugins in your DAW.'),
    'UNIT XP installs next to UNIT 1000 and Lemus ob-poly-xp. It doesn\u2019t replace them.')
add('The ROM files',
    'The Xpander\u2019s software lives in six ROM chips. UNIT XP runs that software, so it needs images of them. File names don\u2019t matter: they are recognised by their content.',
    table([['Usual name', 'What it is'], ['exp1.2-0 to exp1.2-3', 'The four main ROMs, version 1.2, 8 KB each. Required'], ['ca1.4-0, ca1.4-1', 'The two voice ROMs, version 1.4, 8 KB each. Required'],
           ['FACTORY1.SYX', 'The 100 factory patches. Optional: without them the unit\u2019s patches start blank']], 48 * mm),
    table([['System', 'ROM folder'], ['Mac', '~/Library/Application Support/Lemus/ROMs'], ['Windows', '%APPDATA%\\Lemus\\ROMs']]),
    'It is the same folder Lemus uses, so if ob-poly-xp works, UNIT XP does too. The <b>ROMs</b> button at the top of the window shows what is found and opens the folder.',
    'The very first time, the bar says <b>TUNING</b> for about 20 seconds: the Xpander is tuning its oscillators and filters, as the real one does. It happens once.',
    box('We do not support ROM sharing', 'The ROMs are copyrighted by their owners. UNIT XP does not include them, and Transistor Labs will not provide them or say where to find them. '
        'Use only images you have the right to use, such as those read from an Xpander you own, and don\u2019t share them.', colour=RED, bg=colors.HexColor('#fbeeee')))
add('The window', img('window', (0, 563, 1514, 652)),
    table([['Control', 'What it does'], ['HIDE UNIT', 'Hides the Xpander\u2019s own panel and leaves only the editor, in a much smaller window. SHOW UNIT brings it back'],
           ['HIDE EDITOR', 'The other way round: only the Xpander. One of the two is always shown, and your choice is saved with your project'],
           ['REAR', 'The back of the unit, with POWER and MEMORY PROTECT. Click them to switch them'], ['?', 'The computer keys that play the unit\u2019s buttons'],
           ['Tabs', 'The editor\u2019s seven pages, each explained in this manual'], ['\u25c4 name \u25ba'.replace('\u25c4', '&lt;').replace('\u25ba', '&gt;'), 'The patch you hear. The arrows go to the previous and next preset'],
           ['ABOUT', 'Version, credits and links. The Transistor Labs logo opens the store'], ['Corner', 'Drag the bottom right corner to resize the window']]),
    box('Using the knobs', 'Drag up or down. Double-click for zero, or for the middle on the pan knobs. Click the number to type a value. Right-click for MIDI learn.'))
add('How the sound is made', 'Two oscillators make the raw sound, a filter shapes its tone and two amplifiers set its loudness. On its own that would be a steady drone. What makes it move is the <b>matrix</b>.',
    flow(), 'Read a sound in this order: which <b>waves</b> are on, where the <b>filter</b> is, and which rows of the <b>MATRIX</b> are in use. Two rows appear in almost every patch:',
    table([['Row', 'What it does'], ['ENV 2 to VCA 2 VOL, +63', 'Makes the note start and stop with the key. Without it, and with VCA 2 at 0, there is no sound'], ['ENV 1 to VCF FREQ', 'Opens and closes the filter on each note']], 52 * mm))
add('VCO 1 and VCO 2: the oscillators', img('page0', (40, 70, 644, 430), CW * .74),
    table([['Control', 'What it is for'], ['FREQ', 'The pitch, in semitones, from 0 to 63. 12 is an octave up, 24 two'], ['DETUNE', 'Fine tuning, up to half a semitone up or down. A little on each oscillator, in opposite directions, gives a wide, chorused sound'],
           ['PW', 'The width of the PULSE wave: 31 is a square, hollow and full; towards 0 or 63 it gets thin and nasal. Only heard with PULSE on'], ['VOL', 'How much of this oscillator goes into the filter'],
           ['TRI, SAW, PULSE', 'The waves, and you can turn on several at once. TRI is soft, SAW bright and full, PULSE hollow. With none on, the oscillator is silent'],
           ['NOISE', 'VCO 2 only. Hiss, for wind, breath and drums'], ['SYNC', 'VCO 2 only. Locks VCO 2 to VCO 1: moving VCO 2\u2019s FREQ then changes the tone, tearing and vocal, more than the pitch']]),
    P('The MOD switches', h2), table([['Switch', 'On means'], ['KEYS', 'The pitch follows the keyboard. Normally on'], ['GLIDE', 'The pitch slides between notes. See FM / GLIDE. With KEYS also on, it moves in semitone steps (glissando)'],
           ['BEND', 'The pitch bend wheel moves it, two semitones each way'], ['VIBRATO', 'The mod wheel adds vibrato']]))
add('VCF / VCA: the filter and the loudness', img('page0', (646, 70, 996, 430), CW * .34),
    table([['Control', 'What it is for'], ['FREQ', 'Where the filter cuts, from 0 to 127. With the LOW modes, lower is darker'], ['RES', 'Resonance: emphasises the cut-off point. High values whistle, and at 63 the filter can sing by itself'], ['MODE', 'The kind of filter: see the next chapter'],
           ['VCA 1', 'The level into the last stage. Leave it at 63'], ['VCA 2', 'The final loudness. Leave it at 0 and let ENV 2 open it from the matrix. If it is up, the note never stops'],
           ['KEYS', 'The filter follows the keyboard, so high notes stay as bright as low ones'], ['GLIDE', 'The filter slides between notes'], ['BEND, VIBRATO', 'The pitch bend wheel, and the mod wheel\u2019s vibrato, move the filter']]))
add('The 15 filter modes', 'Few analog synths have more than two or three. More dB means a steeper cut and a stronger effect.',
    table([['Mode', 'What it does', 'Good for'], ['LOW 6, 12, 18, 24 dB', 'Removes the highs', 'Basses, pads, brass. LOW 24 dB is the classic sound'], ['HIGH 6, 12, 18 dB', 'Removes the lows', 'Thin, airy sounds; hats; making room for a bass'],
           ['BAND 2-POLE, 4-POLE', 'Leaves only a band in the middle', 'Nasal, telephone and vocal sounds'], ['NOTCH', 'Cuts a hole in the middle', 'Moving it with an LFO sounds like a slow phaser'], ['PHASER', 'Shifts the phase of the sound', 'Swirling pads, moved by an LFO'],
           ['HIGH 12+LOW 6, HIGH 18+LOW 6', 'Removes the lows and softens the highs', 'Hollow, distant sounds'], ['NOTCH+LOW 6, PHASER+LOW 6', 'The same two, darker', 'Warm moving pads']], widths=[46 * mm, 52 * mm, CW - 98 * mm]))
add('FM / GLIDE', img('page0', (998, 70, 1300, 430), CW * .38),
    P('FM: metallic and bell-like sounds', h2), table([['Control', 'What it is for'], ['FM AMOUNT', 'How strongly VCO 2 shakes the target, at audio speed. 0 is off'], ['FM TO', 'VCO 1 for bells, clangs and electric pianos. VCF for a rough, growling filter, strongest with RES at 63']]),
    'VCO 2\u2019s FREQ sets the character. FM uses VCO 2 even with its VOL at 0, so you can hear only the result.',
    P('GLIDE: slides between notes (portamento)', h2), table([['Control', 'What it is for'], ['GLIDE INPUT', 'What is smoothed. KEYBOARD for glide. Any other source comes out smoothed as GLIDE in the matrix'], ['GLIDE TIME', 'How long the slide takes. See the table in <b>Making glide work</b>'],
           ['LEGATO', 'Slides only when you play the next note before letting go of the last'], ['EXPO', 'Starts fast and slows down at the end'], ['EQUAL TIME', 'Every slide takes the same time, however far apart the notes are']]))
add('Making glide work',
    steps('Set <b>GLIDE INPUT</b> to KEYBOARD and <b>GLIDE TIME</b> to about 52.', 'In the MOD switches of VCO 1 and VCO 2, turn <b>GLIDE</b> on and <b>KEYS</b> off for a smooth slide. Leave KEYS on for steps.',
          'For a mono lead, put the unit in unison: see <b>Unison</b>.'),
    table([['GLIDE TIME', '30', '40', '50', '55', '60', '63'], ['Per octave', '0.1 s', '0.1 s', '0.2 s', '1.1 s', '7 s', 'about 30 s'], ['With EQUAL TIME', '0.4 s', '0.7 s', '1.6 s', '', '', '']], 38 * mm),
    box('Why glide can seem random', 'Each note goes to the next of the six voices, and each voice slides from the last note <i>it</i> played, not the last one <i>you</i> played. In unison all six play together, so it always slides from your last note.'))
add('VOICE PAN', img('page0', (1302, 70, 1474, 430), CW * .19),
    'Where each of the six voices sits, from LEFT through MID to RIGHT. Notes take the voices in turn, so with the voices spread your playing moves across the stereo field.',
    table([['Control', 'What it is for'], ['VOICE 1 to 6', 'LEFT, LF2, LF1, MID, RT1, RT2, RIGHT. <b>DIR</b> takes the voice out of the mix: it is heard only at its own VOICE output'], ['SPREAD', 'The Xpander\u2019s default, from left to right'], ['CENTRE', 'All in the middle: for basses, or when the movement bothers'], ['ALTERNATE L / R', 'One note left, the next right']], 40 * mm),
    'This belongs to the unit, not to the patch: it stays as it is when you change patch, and it is saved with your project. In MULTI mode use the unit\u2019s own PAN page.')
add('ENVELOPES', 'An envelope is a movement that happens once per note. There are five, all alike. An envelope does nothing until a row of the <b>MATRIX</b> sends it somewhere.', envelope(),
    img('page1', (120, 46, 1394, 206)),
    table([['Control', 'What it is for'], ['DELAY', 'Wait before it starts. 30 is 0.3 s, 60 about 2 s'], ['ATTACK', 'Time to reach the top. 0 is instant: plucks, basses. Around 45 is a slow second: pads'], ['DECAY', 'Time to fall to the sustain level'], ['SUSTAIN', 'The level it holds while the key is down'], ['RELEASE', 'Time to fade after the key is up'], ['AMP', 'How strong the whole envelope is']]))
add('Envelope switches', table([['Switch', 'On means'],
           ['MULTI', 'Every new note starts the envelope again. Off, a voice that is still held isn\u2019t started again (you notice it when playing legato in unison)'], ['RESET', 'It starts from zero each time instead of from where it was'], ['FREE RUN', 'It runs to the end of its decay even if you let go of the key early: good for percussion'],
           ['NO SUSTAIN', 'It goes through delay, attack, decay and release without stopping, however long you hold the key'], ['LFO TRIG', 'The LFO chosen in LFO SOURCE also starts it, over and over: rhythmic pulses'], ['GATED', 'With LFO TRIG: only while a key is down'],
           ['EXT TRIG', 'Only the trigger socket on the real unit\u2019s back starts it. The plugin has no such socket, so <b>leave it off</b>: the envelope would never start']]),
    box('The usual jobs', 'ENV 1 for the filter and ENV 2 for the loudness, as in the factory patches. That leaves 3, 4 and 5 for pitch, pulse width, FM or anything else.'))
add('LFOS', 'An LFO is a slow wave that repeats: vibrato, tremolo, wobble. There are five, and like the envelopes they need a row in the <b>MATRIX</b>.', img('page2', (365, 46, 1149, 206), CW * .85),
    table([['Control', 'What it is for'], ['SPEED', 'How fast it goes. See the table below'], ['AMP', 'How strong it is. Send a RAMP or the mod wheel here to bring it in'], ['WAVE', 'TRI for vibrato. UP SAW and DN SAW rise or fall and jump back. SQUARE switches between two values: trills. RANDOM jumps to a new value each time. NOISE is a fast, irregular shake. SAMPLE copies another source'],
           ['SAMPLE FROM', 'With SAMPLE: the source it reads, once per cycle'], ['RESTART', 'OFF: it runs freely. SINGLE: restarts with a note, but not on legato. MULTI: restarts on every note. EXT TRIG has no use in the plugin'], ['START POINT', 'Where in the wave it restarts: 0 the beginning, 31 halfway'],
           ['SMOOTH', 'Rounds the corners of the wave. It works on the VCO, VCF, VCA and FM destinations. For others, use GLIDE INPUT']]),
    table([['SPEED', '0', '15', '30', '40', '50', '54', '60'], ['Cycles a second', '0.04', '0.3', '1.1', '1.8', '3.7', '5 (vibrato)', '11']], 36 * mm))
add('RAMPS', 'A ramp does one thing: when a note starts, it rises in a straight line from nothing to full, and stays there. Its job is to <b>fade a modulation in</b>, like a singer who holds a note plain and then adds vibrato.', ramp(),
    img('page3', (160, 90, 780, 250), CW * .8),
    table([['Control', 'What it is for'], ['TIME', 'How long the rise takes. See the table below'], ['MULTI', 'Starts again on every note, legato included'], ['LFO TRIG', 'The LFO chosen in LFO SOURCE also starts it again, over and over'], ['GATED', 'With LFO TRIG: only while a key is down'], ['EXT TRIG', 'Has no use in the plugin: leave it off']]),
    table([['TIME', '20', '30', '40', '50', '55', '60', '63'], ['Seconds', '0.2', '0.5', '0.8', '2', '4', '12', '36']]),
    box('Try it: vibrato that comes in late', steps('LFO 1: WAVE TRI, SPEED 50, <b>AMP 0</b>.', 'RAMP 1: TIME 48.', 'MATRIX: LFO 1 to VCO 1 FREQ, +45. Another row: RAMP 1 to LFO 1 AMP, +63.', 'Hold a note. The vibrato arrives over about a second and a half.'),
        'A negative amount turns a ramp round: it fades something <i>out</i>.'))
add('TRACKS', 'A track takes any source and <b>bends it into another shape</b>. As the input goes from its lowest to its highest, the output goes through the five points. Think of it as a curve you draw with five dots.', tracks(),
    img('page3', (786, 130, 1360, 210), CW * .8),
    table([['Control', 'What it is for'], ['INPUT', 'The source to bend. The result is TRACK 1, 2 or 3 in the matrix'], ['POINT 1 to 5', 'The output for the lowest input, a quarter of the way, the middle, three quarters and the highest. <b>0 15 31 47 63 changes nothing</b>']]),
    'With inputs that only go up (velocity, envelopes, ramps, the wheels), POINT 1 is zero. With those that go both ways (LFOs, the bend wheel), POINT 3 is the centre.',
    box('What to use it for', '<b>Different at each end of the keyboard:</b> INPUT KEYBOARD, points 63 31 0 0 0, sent to VCF FREQ, opens the filter only on low notes.',
        '<b>The wheel as a switch:</b> INPUT MOD WHEEL, points 0 0 0 0 63. Nothing happens until the last quarter of its travel.', '<b>Velocity that suits your hands:</b> INPUT VELOCITY, points 0 30 48 58 63, for a lighter touch.',
        'If you don\u2019t need any of this, leave the tracks alone: most patches don\u2019t use them.'))
add('MATRIX', 'Each row connects one thing that moves to one thing to be moved. Twenty rows, and any source to any destination.', img('page4'),
    table([['Part of a row', 'What it is for'], ['Top menu', 'The source: what moves. OFF frees the row'], ['Bottom menu', 'The destination: what it moves'], ['AMOUNT', 'How much, from -63 to +63. Negative turns it round. Small amounts move pitch very little: vibrato needs around 45'],
           ['STEPS', 'Moves in steps instead of smoothly. On a pitch the steps are semitones'], ['Red number', 'That destination already has six sources, the Xpander\u2019s limit. Free one first']]))
add('Matrix sources', table([['Source', 'What it is'], ['KEYBOARD', 'The note you play: higher notes, more'], ['GLIDE', 'The output of GLIDE: its input, smoothed'], ['VELOCITY, REL VELOCITY', 'How hard you press the key, and how fast you let go (if your keyboard sends it)'], ['AFTERTOUCH', 'Pressing the keys down after playing'],
           ['TRACK 1 to 3', 'The bent curves of the TRACKS'], ['RAMP 1 to 4', 'The rises of the RAMPS'], ['ENV 1 to 5', 'The envelopes'], ['LFO 1 to 5', 'The LFOs'], ['VIBRATO', 'A sixth LFO that the mod wheel brings in. Its settings are on the unit: MASTER PAGE, then VIB'],
           ['BEND', 'The pitch bend wheel'], ['MOD WHEEL', 'The modulation wheel (CC 1)'], ['PEDAL 1, PEDAL 2', 'The unit\u2019s pedals. With nothing assigned they read as <b>fully down</b>. To use a MIDI controller: on the unit, MASTER PAGE, MIDI, CTRLS, with CONTROL on under ENABLES']], 48 * mm),
    P('Destinations', h2), 'VCO 1 and 2 FREQ, PW and VOL; VCF FREQ and RES; VCA 1 and VCA 2 VOL; each LFO\u2019s SPEED and AMP; each envelope\u2019s DELAY, ATTACK, DECAY, RELEASE and AMP; FM AMOUNT; GLIDE TIME.')
add('Matrix recipes', 'Starting points: adjust the amounts by ear.', table([['For', 'Row', 'And also'], ['Filter that closes on each note', 'ENV 1 to VCF FREQ, +40', 'VCF FREQ low; ENV 1 SUSTAIN low'], ['Play harder, brighter', 'VELOCITY to VCF FREQ, +30', ''], ['Play harder, louder', 'VELOCITY to VCA 1 VOL, +40', 'VCA 1 at about 30'],
           ['Mod wheel opens the filter', 'MOD WHEEL to VCF FREQ, +50', 'The smoothest way to sweep it live'], ['Moving, chorused pulse', 'LFO 2 to VCO 1 PW, +25', 'PULSE on, PW 31, LFO 2 SPEED 25'], ['Wobble bass', 'LFO 1 to VCF FREQ, +50', 'LFO 1 SQUARE or TRI, SPEED 50'],
           ['Bell that softens', 'ENV 3 to FM AMOUNT, +50', 'FM TO VCO 1; ENV 3 SUSTAIN 0, DECAY 45'], ['Sync lead', 'ENV 3 to VCO 2 FREQ, +50', 'SYNC on; VCO 2 VOL 63'], ['Aftertouch vibrato', 'AFTERTOUCH to LFO 1 AMP, +63; LFO 1 to VCO 1 FREQ, +45', 'LFO 1 AMP 0, SPEED 50'], ['Short high notes, long low ones', 'KEYBOARD to ENV 2 RELEASE, -30', 'ENV 2 RELEASE 45']],
          widths=[46 * mm, 66 * mm, CW - 112 * mm]))
add('RANDOM', img('page5', (170, 115, 1345, 380), CW * .9), table([['Control', 'What it is for'], ['WHAT TO RANDOMIZE', 'Which parts of the patch may change. The rest stays as it is'], ['AMOUNT', 'Low makes a variation of what you hear. 100 % makes a new patch'],
           ['KEEP IT PLAYABLE', 'Keeps the result audible and in tune with the keyboard: leave it on unless you want accidents'], ['RANDOMIZE', 'Rolls'], ['UNDO', 'Goes back to the sound before the last roll']], 46 * mm), 'Nothing is stored until you save it on the PRESETS page.')
add('PRESETS', img('page6'), table([['Control', 'What it is for'], ['The list', 'UNIT: the 100 patches in the Xpander\u2019s memory. MY PRESETS: your own library. Click one to load it, and the star to make it a favourite'], ['SAVE AS NEW', 'Saves the sound you hear to MY PRESETS. The long name is for you; the 8 characters are what the Xpander shows'],
           ['OVERWRITE', 'Replaces the selected preset of yours with the sound you hear'], ['APPLY', 'Keeps a changed name or category'], ['DELETE', 'Removes it. It asks again first'], ['STORE TO UNIT', 'Puts the sound into the unit\u2019s memory, program 00 to 99, replacing what was there'],
           ['LOAD SYSEX', 'Imports patches from a .syx file for the Xpander or Matrix-12'], ['EXPORT SYX', 'Saves the sound as a .syx file, which a real Xpander can load too']], 36 * mm),
    'Loading one of your presets doesn\u2019t change the unit\u2019s 100 patches. Your library is shared by all your projects. The unit\u2019s memory belongs to each project and is saved with it.')
add('MIDI and automation', '<b>Automation.</b> Every control of the editor is a plugin parameter. In Ableton Live, click <b>Configure</b> on the device and move a control to add it.',
    '<b>MIDI learn.</b> Right-click a control, choose <b>MIDI learn</b> and move a knob on your controller. The control\u2019s name shows its CC number. Right-click again to forget it. Your choices are saved with the project.',
    table([['CC', 'Set from the start', 'CC', 'Set from the start'], ['74', 'VCF FREQ', '75', 'ENV 2 DECAY'], ['71', 'VCF RES', '79', 'ENV 2 SUSTAIN'],
           ['73', 'ENV 2 ATTACK', '72', 'ENV 2 RELEASE'], ['76', 'LFO 1 SPEED', '77', 'LFO 1 AMP']], widths=[14 * mm, CW / 2 - 14 * mm, 14 * mm, CW / 2 - 14 * mm]),
    table([['Message', 'What it does'], ['Program Change 0 to 99', 'Selects that patch of the unit'], ['Pitch bend, mod wheel, aftertouch', 'The sources BEND, MOD WHEEL and AFTERTOUCH'], ['SysEx', 'Oberheim\u2019s own patch dumps and edits are understood']], 58 * mm),
    box('For the smoothest sweeps', 'The Xpander takes about 25 changes a second from outside, so a fast sweep of a knob can step. The mod wheel, bend, aftertouch, envelopes and LFOs run inside the unit and don\u2019t have that limit. To sweep the filter while playing, send MOD WHEEL to VCF FREQ in the matrix.'))
add('Unison', 'To play all six voices on one note, for big mono basses and leads:', steps('Press <b>MASTER PAGE</b> on the unit.', 'Press the button under <b>ZONE</b>, then the one under <b>MODE</b>.', 'Turn knob 1 to <b>UNI-LOW</b> (the lowest key you hold plays) or <b>UNI-HIGH</b> (the highest).'),
    'Set it back to <b>ROTATE</b> to play chords. It belongs to the unit, so it stays when you change patch. VOICE PAN on SPREAD makes a unison sound very wide.')
add('Separate outputs', 'Each voice also has its own output, VOICE 1 to VOICE 6, next to the main stereo pair. In your DAW, choose them as the audio input of other tracks to treat each voice differently. Set a voice to <b>DIR</b> in VOICE PAN to take it out of the main mix.')
add('If something is wrong', table([['What happens', 'What to do'], ['ROMs missing', 'Click <b>ROMs</b> at the top to see which file isn\u2019t found'], ['TUNING', 'Wait about 20 seconds. Only the first time'], ['No sound', 'Check that a wave is on and its VOL is up, that VCA 1 is up, and that the matrix has ENV 2 to VCA 2 VOL. Check that EXT TRIG is off on ENV 2'],
           ['Notes never stop', 'Set VCA 2 to 0'], ['One voice is missing', 'Its VOICE PAN is on DIR'], ['No glide', 'Turn on the GLIDE switches of the VCOs, and set GLIDE TIME above 50'], ['A knob does nothing', 'An envelope, LFO, ramp or track needs a row in the matrix. PW needs PULSE. SAMPLE FROM needs WAVE on SAMPLE'],
           ['MULTI MODE: PRESS SINGLE TO EDIT', 'The editor works on single patches. Press SINGLE PATCH on the unit, or load a preset'], ['Can\u2019t store to the unit', 'MEMORY PROTECT is on: click REAR and switch it off'], ['The window is too tall', 'Use HIDE UNIT, or drag the corner']], 52 * mm))
add('The Xpander\u2019s own names', 'The unit\u2019s displays keep Oberheim\u2019s 1984 names. The editor uses today\u2019s:', table([['On the unit', 'In the editor', 'On the unit', 'In the editor'], ['LAG', 'GLIDE (SMOOTH on the LFOs)', 'DADR', 'NO SUSTAIN'], ['LEVER 1, LEV 1', 'BEND', 'RAMP RATE', 'TIME'], ['LEVER 2, LEV 2', 'MOD WHEEL', 'QUANTIZE', 'STEPS'],
           ['PRESSURE', 'AFTERTOUCH', 'RETRIG MODE', 'RESTART'], ['KEYBD', 'KEYS, KEYBOARD', 'RETRIG', 'START POINT'], ['VIB', 'VIBRATO', '4 POLE LOW', 'LOW 24 dB']], widths=[34 * mm, 53 * mm, 34 * mm, CW - 121 * mm]))
add('Credits and license', '<b>UNIT XP</b> is made by Transistor Labs. Contact: ticcoross@gmail.com. Store: https://ticcoross.gumroad.com/',
    'The sound engine is <b>Lemus ob-poly-xp</b> by lemus-dev (https://github.com/lemus-dev/lemus). SysEx control numbers were checked against <b>XplorerEditor</b> by xplorer2716. All three are free software under the GNU Affero General Public License, version 3. UNIT XP\u2019s source is at https://github.com/Spunkmeyer77/lemus.',
    'Oberheim and Xpander are names of their owners, used only to say what is emulated. UNIT XP is not affiliated with Oberheim.')

d = Doc(OUT, pagesize=A4, title='UNIT XP User Manual', author='Transistor Labs')
f = Frame(18 * mm, 16 * mm, W - 36 * mm, H - 28 * mm, leftPadding=0, rightPadding=0)
d.addPageTemplates([PageTemplate('cover', [f], onPage=cover), PageTemplate('normal', [f], onPage=page)])
d.multiBuild(story)
