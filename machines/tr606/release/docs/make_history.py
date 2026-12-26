"""TR-6oh6 update history (Transistor Labs).  python3 make_history.py VERSION PANEL.png   (no dates in it)"""
import os
import sys
from reportlab.lib.pagesizes import A4
from reportlab.lib.units import mm
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.platypus import BaseDocTemplate, Frame, Image, KeepTogether, PageTemplate, Paragraph, Spacer
from svglib.svglib import svg2rlg
from reportlab.graphics import renderPDF

VERSION, PANEL = sys.argv[1], sys.argv[2]
HERE = os.path.dirname(os.path.abspath(__file__))
W, H = A4
DARK, ORANGE, INK, CREAM = (colors.HexColor(c) for c in ('#232322', '#c75728', '#1c1c18', '#f2f2ec'))
body = ParagraphStyle('b', fontName='Helvetica', fontSize=11, leading=15.5, textColor=INK, leftIndent=12, bulletIndent=0, spaceAfter=3)
h2 = ParagraphStyle('h2', fontName='Helvetica-Bold', fontSize=14, leading=18, spaceBefore=4, spaceAfter=6, textColor=ORANGE)
HEAD = 38 * mm

# newest first
VERSIONS = [
    ('0.1.2 beta', [
        'Draw steps: in PATTERN WRITE with the pattern running, hold the mouse button and drag along the step keys. '
        'Every step you cross turns on. Start on a lit step to erase instead.',
        'MIDI PRINT: drag this button onto a MIDI track to get the selected pattern, or chain, as a MIDI clip. It prints '
        'what you hear: muted drums are left out and flams are kept as flam notes.',
        'HELP turns the small help windows under the mouse on and off. They are off by default, and the choice is remembered.',
    ]),
    ('0.1.1 beta', [
        'TRACK/INSTRUMENT and MODE change only when you click a label. The mouse wheel and dragging no longer move them.',
        'Shift-click an instrument label to mute that drum, Cmd-click (Ctrl-click on Windows) to solo it. '
        'A frame round the label shows it: red for mute, orange for solo.',
        'A new TR-6oh6 opens with all its patterns and tracks empty. Projects keep the patterns they were saved with. '
        'State > Reset also empties the memory.',
        'TR-6oh6 can have its own panel artwork: TR-6oh6-maker, TR-6oh6-name, TR-6oh6-model and TR-6oh6-tagline '
        '(.svg or .png) in the ROM folder. A place without one uses the ro-drums-606 file.',
    ]),
    ('0.1.0 beta', [
        'First version, made from the Lemus ro-drums-606 0.1.4 emulation.',
        'OUT: every drum can have its own output, at the same level as in the mix.',
        'MUTE and SOLO for every drum.',
        'FLAM for every drum, on accented steps or on every hit, with a FLAM TIME knob from 8 to 50 ms. '
        'MIDI notes two octaves above a drum\u2019s note play it with a flam.',
        'QUALITY: ECO does about 42 % less CPU work than ro-drums-606 on a busy pattern; HD runs at the full rate.',
        'New panel strip with a hit lamp for every drum and the version number, and a new About window.',
    ]),
]


def svg(c, name, x, y, w):
    d = svg2rlg(os.path.join(HERE, '..', '..', 'brand', name))
    s = w / d.width
    c.saveState(); c.translate(x, y); c.scale(s, s); renderPDF.draw(d, c, 0, 0); c.restoreState()


def page(c, d):
    c.saveState()
    c.setFillColor(DARK); c.rect(0, H - HEAD, W, HEAD, fill=1, stroke=0)
    c.setFillColor(ORANGE); c.rect(0, H - HEAD - 1.2 * mm, W, 1.2 * mm, fill=1, stroke=0)
    svg(c, 'tl_icon_white.svg', 18 * mm, H - HEAD + 8 * mm, 19 * mm)
    c.setFillColor(CREAM); c.setFont('Helvetica-Bold', 25)
    c.drawString(43 * mm, H - HEAD + 20 * mm, 'TR-6oh6')
    svg(c, 'tl_wordmark_white.svg', 43 * mm, H - HEAD + 10.5 * mm, 44 * mm)
    c.setFont('Helvetica-Bold', 14); c.drawRightString(W - 18 * mm, H - HEAD + 21 * mm, 'Update History')
    c.setFont('Helvetica', 10.5); c.drawRightString(W - 18 * mm, H - HEAD + 11.5 * mm, 'Version ' + VERSION)
    c.setFillColor(colors.HexColor('#5b5b55')); c.setFont('Helvetica', 8.5)
    c.drawString(18 * mm, 14 * mm, 'Free software under the GNU AGPLv3. Emulation by the Lemus project. Not affiliated with Roland or Lemus.')
    c.drawString(18 * mm, 9.5 * mm, 'ticcoross@gmail.com   \u00b7   https://ticcoross.gumroad.com/')
    c.drawRightString(W - 18 * mm, 9.5 * mm, str(d.page))
    c.restoreState()


d = BaseDocTemplate(os.path.join(HERE, f'TR-6oh6 {VERSION} Update History.pdf'), pagesize=A4, title='TR-6oh6 Update History',
                    author='Transistor Labs', invariant=1)
d.addPageTemplates([PageTemplate('p', [Frame(18 * mm, 20 * mm, W - 36 * mm, H - HEAD - 28 * mm, leftPadding=0, rightPadding=0)], onPage=page)])
w = W - 36 * mm
from PIL import Image as PI
im = PI.open(PANEL)
story = [Image(PANEL, w, w * im.height / im.width), Spacer(1, 10)]
for v, items in VERSIONS:  # a version never breaks across pages
    story.append(KeepTogether([Paragraph('Version ' + v, h2)] + [Paragraph(i, body, bulletText='\u2022') for i in items] + [Spacer(1, 8)]))
d.build(story)
