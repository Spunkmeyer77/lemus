# make_history.py VERSION PICTURES OUT.pdf: UNIT XP's update history (no dates). PICTURES holds
# page0.png (xpanderunittest DIR) and the two logos as icon.png and word.png.
import sys
from PIL import Image
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.platypus import BaseDocTemplate, Frame, KeepTogether, NextPageTemplate, PageBreak, PageTemplate, Paragraph, Spacer

VERSION, PICS, OUT = sys.argv[1:4]
BLUE, DARK, INK, GREY = map(colors.HexColor, ('#526291', '#1f1f21', '#1c1e23', '#5b616c'))
W, H = A4
HISTORY = [
    ('0.1.2 beta', [
        'VOICE PAN on the first page: where each of the six voices sits in the stereo field, with SPREAD, CENTRE and '
        'ALTERNATE L / R. Automatable, and a MIDI controller for each. It is the unit\u2019s own setting, so it stays '
        'as it is when you change patch.',
        'Today\u2019s names on the editor: LAG is GLIDE, LEV 1 BEND, LEV 2 MOD WHEEL, PRES AFTERTOUCH, KEYBD KEYS, VIB VIBRATO, '
        'QNT STEPS, DADR NO SUSTAIN, RAMP RATE TIME; the LFOs\u2019 LAG is SMOOTH and their retrigger RESTART and START POINT. '
        'Filter modes in dB, matrix destinations in full.',
        'A line on RAMP / TRACK that says what each is for.',
        'Complete user manual.',
    ]),
    ('0.1.1 beta', [
        'HIDE UNIT / SHOW UNIT in the bar: hide the Xpander\u2019s own panel and keep only the editor, in a much smaller '
        'window. Show the unit, the editor or both; the choice is saved with your project.',
    ]),
    ('0.1.0 beta', [
        'First version. Sound engine: Lemus ob-poly-xp 0.1.5, running the Xpander\u2019s own firmware.',
        'An editor under the Xpander\u2019s face with all 187 parameters of a patch: VCO 1 and 2, VCF / VCA, FM / LAG, '
        'five envelopes, five LFOs, four ramps and three tracking generators.',
        'The modulation matrix as 20 rows: source, amount, quantize, destination.',
        'Every control is an automatable plugin parameter, and the knobs follow the patch.',
        'MIDI learn: right-click any control, then move a controller. Some are mapped from the start (CC 74 filter '
        'frequency, CC 71 resonance).',
        'PRESETS: the unit\u2019s 100 patches and a library of your own, with favourites, categories, search, SysEx import '
        'and export, and storing to the unit.',
        'RANDOM: choose what to roll and how much, keep it playable, UNDO.',
        'HIDE EDITOR shows only the Xpander\u2019s own panel.',
    ]),
]
h1 = ParagraphStyle('h1', fontName='Helvetica-Bold', fontSize=17, leading=22, spaceAfter=8, textColor=INK)
h2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=12, leading=16, spaceAfter=4, textColor=BLUE)
item = ParagraphStyle('i', fontName='Helvetica', fontSize=11, leading=15.5, leftIndent=12, bulletIndent=0, spaceAfter=4, textColor=INK)


def cover(c, d):
    c.setFillColor(DARK); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(BLUE); c.rect(0, H - 8 * mm, W, 8 * mm, fill=1, stroke=0)
    c.drawImage(PICS + '/icon.png', W / 2 - 22 * mm, H - 95 * mm, 44 * mm, 50 * mm, mask='auto', preserveAspectRatio=True)
    c.drawImage(PICS + '/word.png', W / 2 - 60 * mm, H - 115 * mm, 120 * mm, 12 * mm, mask='auto', preserveAspectRatio=True)
    c.setFillColor(colors.white); c.setFont('Helvetica-Bold', 34); c.drawCentredString(W / 2, H - 145 * mm, 'UNIT XP')
    c.setFillColor(colors.HexColor('#c9ced6')); c.setFont('Helvetica', 13)
    c.drawCentredString(W / 2, H - 155 * mm, 'Oberheim Xpander emulation with a full parameter editor')
    c.setFillColor(colors.HexColor('#b4bb8c')); c.setFont('Helvetica-Bold', 14)
    c.drawCentredString(W / 2, H - 168 * mm, 'Update History   \u00b7   Version ' + VERSION)
    im = Image.open(PICS + '/page0.png'); w = W - 40 * mm
    c.drawImage(PICS + '/page0.png', 20 * mm, 42 * mm, w, w * im.height / im.width)
    c.setFillColor(colors.HexColor('#8d94a0')); c.setFont('Helvetica', 9)
    c.drawCentredString(W / 2, 22 * mm, 'Sound engine: Lemus ob-poly-xp (AGPL-3.0). Not affiliated with Oberheim.')
    c.drawCentredString(W / 2, 16 * mm, 'ticcoross@gmail.com   \u00b7   https://ticcoross.gumroad.com/')


def page(c, d):
    c.setFillColor(BLUE); c.rect(0, H - 4 * mm, W, 4 * mm, fill=1, stroke=0)
    c.setFillColor(GREY); c.setFont('Helvetica', 8)
    c.drawString(18 * mm, 10 * mm, f'UNIT XP {VERSION}  \u00b7  Transistor Labs  \u00b7  Update History')
    c.drawRightString(W - 18 * mm, 10 * mm, str(d.page))


d = BaseDocTemplate(OUT, pagesize=A4, title='UNIT XP Update History', author='Transistor Labs')
f = Frame(18 * mm, 18 * mm, W - 36 * mm, H - 36 * mm)
d.addPageTemplates([PageTemplate('cover', [f], onPage=cover), PageTemplate('normal', [f], onPage=page)])
story = [NextPageTemplate('normal'), PageBreak(), Paragraph('Update History', h1)]
for v, items in HISTORY:  # a version never breaks across pages
    story.append(KeepTogether([Paragraph('Version ' + v, h2)] + [Paragraph(t, item, bulletText='\u2022') for t in items] + [Spacer(1, 8)]))
d.build(story)
