#!/usr/bin/env python3
"""Draws the Livecut window artwork (PNG, 1x and 2x) and writes editor.uidesc.

Run from anywhere:  python3 -I make_gui.py
Needs: python3 playwright with chromium. Font: ../Michroma.ttf (OFL).
Edit the ITEMS / HEADS / GROUPS tables below to change the layout.
"""
import base64, os
from xml.sax.saxutils import quoteattr

HERE = os.path.dirname(os.path.abspath(__file__))
RES = os.path.dirname(HERE)
W, H = 1030, 470
A, B, D, C = 20, 280, 540, 790  # columns: global, cut, cut styles, effects

# kind, x, y, control tag, label, group (None = main background)
S, L, T = 'stepper', 'slider', 'switch'
ITEMS = [
    (S, A, 64, 'CutProc', 'cutproc', None), (S, A, 88, 'SubDiv', 'subdiv', None), (S, A, 112, 'Seed', 'seed', None),
    (L, A, 142, 'Fade', 'fade', None),
    (L, A, 176, 'MinAmp', 'minamp', None), (L, A, 204, 'MaxAmp', 'maxamp', None),
    (L, A, 238, 'MinPan', 'minpan', None), (L, A, 266, 'MaxPan', 'maxpan', None),
    (L, A, 300, 'MinPitch', 'minpitch', None), (L, A, 328, 'MaxPitch', 'maxpitch', None),
    (L, A, 362, 'Duty', 'duty', None), (L, A, 390, 'FillDuty', 'fillduty', None),
    (S, B, 50, 'MaxPhrase', 'maxphrs', None), (S, B, 74, 'MinPhrase', 'minphrs', None),
    (S, B, 116, 'CutProc11MaxRepeat', 'maxrep', 'cutproc11'), (S, B, 140, 'CutProc11MinRepeat', 'minrep', 'cutproc11'),
    (L, B, 168, 'CutProc11Stutter', 'stutter', 'cutproc11'), (L, B, 196, 'CutProc11Area', 'area', 'cutproc11'),
    (L, B, 242, 'WarpCutStraight', 'straight', 'warpcut'), (L, B, 270, 'WarpCutRegular', 'regular', 'warpcut'),
    (L, B, 298, 'WarpCutRitard', 'ritard', 'warpcut'), (L, B, 326, 'WarpCutSpeed', 'speed', 'warpcut'),
    (L, B, 372, 'SQPusherActivity', 'activity', 'sqpusher'),
    (L, D, 64, 'BeatAccentStrength', 'accent', 'beataccent'), (L, D, 92, 'BeatAccentSyncopation', 'syncope', 'beataccent'),
    (S, D, 144, 'MotifLength', 'length', 'motif'), (L, D, 172, 'MotifVariationAmount', 'variation', 'motif'),
    (S, D, 200, 'MotifRepeatCount', 'repeats', 'motif'),
    (S, D, 256, 'CallPatternLength', 'length', 'call'), (L, D, 284, 'CallResponseChange', 'change', 'call'),
    (S, D, 312, 'CallAlternateEvery', 'every', 'call'),
    (T, C, 64, 'Crusher', 'crusher', None),
    (L, C, 96, 'CrusherMinBits', 'minbits', None), (L, C, 124, 'CrusherMaxBits', 'maxbits', None),
    (L, C, 158, 'CrusherMinFreq', 'minfreq', None), (L, C, 186, 'CrusherMaxFreq', 'maxfreq', None),
    (T, C, 232, 'Comb', 'comb', None), (S, C, 256, 'CombType', 'type', None),
    (L, C, 284, 'CombFeedback', 'feedback', None), (L, C, 318, 'CombMinDelay', 'mindelay', None),
    (L, C, 346, 'CombMaxDelay', 'maxdelay', None),
]
# text, centre x, baseline y, group
HEADS = [
    ('global', A + 110, 56, None), ('cutproc11', B + 110, 110, 'cutproc11'), ('warpcut', B + 110, 236, 'warpcut'),
    ('sqpusher', B + 110, 366, 'sqpusher'), ('beat accent', D + 110, 56, 'beataccent'),
    ('motif + variation', D + 110, 136, 'motif'), ('call + response', D + 110, 248, 'call'),
    ('bitcrusher', C + 110, 56, None), ('comb', C + 110, 226, None),
]
# name -> container rect (x, y, w, h); the cut styles fade when not selected
GROUPS = {
    'cutproc11': (B - 5, 98, 230, 128), 'warpcut': (B - 5, 226, 230, 130), 'sqpusher': (B - 5, 356, 230, 50),
    'beataccent': (D - 5, 46, 230, 76), 'motif': (D - 5, 126, 230, 100), 'call': (D - 5, 238, 230, 100),
}
CUTVIS = (D + 5, 370, 130, 50)  # little coloured boxes that flash with each cut
STEP_TAGS = {}  # filled below


# hover text per control tag; the first group is from LiveCut Enhanced, the cut styles after it come from the source
HELP = {
    'CutProc': 'Cutting style. CutProc11: classic repeats with stutters. WarpCut: repeats that speed up or slow down. '
               'SQPusher: Squarepusher-style fills. Beat Accent, Motif + Variation and Call + Response split beats.',
    'SubDiv': 'Number of subdivisions per bar - the rhythmic grid Livecut cuts to. Higher values slice the audio finer.',
    'Seed': 'Seed for the random generator. The same seed replays the same sequence of cutting decisions.',
    'Fade': 'Fade in/out applied to every cut, in milliseconds. Longer fades soften the clicks at cut boundaries.',
    'MinPhrase': 'Shortest phrase length, in bars. A new cutting pattern is chosen for every phrase.',
    'MaxPhrase': 'Longest phrase length, in bars. A new cutting pattern is chosen for every phrase.',
    'Duty': 'How much of each repeat slot is played. Below 100% leaves gaps of silence between repeats, like a gate.',
    'FillDuty': 'Same as Duty, but for fills - the ornament cuts placed towards the end of a phrase.',
    'MinAmp': 'Lower bound for the random loudness of each cut.',
    'MaxAmp': 'Upper bound for the random loudness of each cut.',
    'MinPan': 'Lower bound for the random stereo position of each cut (-100 = left, +100 = right).',
    'MaxPan': 'Upper bound for the random stereo position of each cut (-100 = left, +100 = right).',
    'MinPitch': 'Lower bound for the random pitch shift of each cut, in cents (100 cents = 1 semitone).',
    'MaxPitch': 'Upper bound for the random pitch shift of each cut, in cents (100 cents = 1 semitone).',
    'CutProc11MinRepeat': 'Fewest times a cut may be repeated within a block.',
    'CutProc11MaxRepeat': 'Most times a cut may be repeated within a block.',
    'CutProc11Stutter': 'Chance of a stutter - a burst of very fast repeats at the end of a phrase.',
    'CutProc11Area': 'How much of the phrase is open to stutters. Larger values let stutters start earlier.',
    'WarpCutStraight': 'Chance of playing a block straight through, without warped repeats.',
    'WarpCutRegular': 'Chance of regular, evenly spaced repeats.',
    'WarpCutRitard': 'Chance that warped repeats slow down (ritard) instead of speeding up.',
    'WarpCutSpeed': 'Acceleration factor for warped repeats. Lower values give a more extreme speed-up or slow-down.',
    'SQPusherActivity': 'Density of fills. Higher values trigger Squarepusher-style fill patterns more often.',
    'BeatAccentStrength': 'Chance that a strong beat (the 1st and 3rd of the bar) is cut in two halves.',
    'BeatAccentSyncopation': 'Chance that a weak beat (the 2nd and 4th of the bar) is cut in two halves.',
    'MotifLength': 'Length of the random split pattern, in beats (1-8). The pattern loops through the phrase.',
    'MotifVariationAmount': 'Chance that each beat of the pattern flips between split and whole when it is varied.',
    'MotifRepeatCount': 'How many times the pattern plays unchanged before a new variation is made (1-8).',
    'CallPatternLength': 'Length of the call and response patterns, in beats (1-8).',
    'CallResponseChange': 'Chance that a beat of the response differs from the call.',
    'CallAlternateEvery': 'Number of bars after which play switches between call and response (1-8).',
    'Crusher': 'Enable the bit crusher. Its settings are re-randomised for every cut.',
    'CrusherMinBits': 'Lower bound for the random bit depth per cut. Fewer bits means more distortion.',
    'CrusherMaxBits': 'Upper bound for the random bit depth per cut. Fewer bits means more distortion.',
    'CrusherMinFreq': 'Lower bound for the random sample-rate reduction per cut, in Hz.',
    'CrusherMaxFreq': 'Upper bound for the random sample-rate reduction per cut, in Hz.',
    'Comb': 'Enable the comb filter. Its delay time is re-randomised for every cut.',
    'CombType': 'FeedFwd mixes the delayed signal in once, a gentle phasing. FeedBack recirculates it, a sharper metallic resonance.',
    'CombFeedback': 'Amount of signal recirculated through the comb filter (FeedBack type only).',
    'CombMinDelay': 'Lower bound for the random comb delay time per cut, in milliseconds.',
    'CombMaxDelay': 'Upper bound for the random comb delay time per cut, in milliseconds.',
}
assert {i[3] for i in ITEMS} <= set(HELP), {i[3] for i in ITEMS} - set(HELP)


def font_b64():
    return base64.b64encode(open(os.path.join(RES, 'Michroma.ttf'), 'rb').read()).decode()


def svg(group, rect, bg):
    x0, y0, w, h = rect
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{x0} {y0} {w} {h}">',
         '<style>@font-face{font-family:M;src:url(data:font/ttf;base64,%s)} '
         'text{font-family:M;fill:#111;text-transform:uppercase}</style>' % font_b64(),
         '<defs><linearGradient id="o" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffc04a"/>'
         '<stop offset="1" stop-color="#f29a12"/></linearGradient>'
         '<linearGradient id="k" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff"/>'
         '<stop offset="1" stop-color="#999"/></linearGradient></defs>']
    if bg:
        o.append(f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" fill="#fff"/>')

    def t(x, y, s, size=7, a='start', c='#111'):
        o.append(f'<text x="{x}" y="{y}" font-size="{size}" text-anchor="{a}" style="fill:{c}">{s}</text>')

    def r(x, y, w, h, f, s='none'):
        o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{h / 2}" fill="{f}" stroke="{s}"/>')

    def knob(x, y, rad, sign=''):
        o.append(f'<circle cx="{x}" cy="{y}" r="{rad}" fill="url(#k)" stroke="#555"/>')
        if sign:
            o.append(f'<circle cx="{x}" cy="{y}" r="{rad - 3}" fill="#777"/><path d="M{x - 4} {y}h8'
                     + (f'M{x} {y - 4}v8' if sign == '+' else '') + '" stroke="#ffc04a" stroke-width="2"/>')

    if bg:
        t(W / 2, 24, 'livecut', 22, 'middle', '#555')
        t(W / 2, 40, 'by mdsp @ smartelectronix', 9, 'middle', '#444')
        for i, s in enumerate(['original algorithms by nick collins', 'http://www.cus.cam.ac.uk/nc272/',
                               'in bbcut library for supercollider']):
            t(B + 110, 418 + i * 12, s, 6, 'middle')
        t(A, H - 10, 'www.smartelectronix.com', 8, 'start', '#555')
        o.append(f'<circle cx="{W - 20}" cy="{H - 20}" r="6" fill="none" stroke="#777" stroke-width="3" '
                 'stroke-dasharray="3 2"/>')
    for s, cx, y, g in HEADS:
        if g == group:
            t(cx, y, s, 10, 'middle', '#666')
    for kind, x, y, tag, name, g in ITEMS:
        if g != group:
            continue
        if kind == S:
            r(x, y, 220, 20, '#fbdca4', '#b99'); r(x, y, 110, 20, 'url(#o)')
            knob(x + 96, y + 10, 10, '-'); knob(x + 119, y + 10, 10, '+'); t(x + 136, y + 13, name)
        elif kind == L:
            r(x + 45, y + 8, 105, 18, '#fbdca4'); r(x + 45, y + 8, 95, 18, 'url(#o)')
            r(x, y, 150, 11, '#ddd', '#777'); t(x + 216, y + 21, name, 7, 'end')
        else:
            r(x + 44, y, 130, 20, '#fbdca4'); t(x + 103, y + 13, name)
    o.append('</svg>')
    return ''.join(o)


def knob_svg():
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="12" height="12"><defs>'
            '<linearGradient id="k" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#fff"/>'
            '<stop offset="1" stop-color="#999"/></linearGradient></defs>'
            '<circle cx="6" cy="6" r="5.5" fill="url(#k)" stroke="#555"/></svg>')


def switch_svg():  # two frames, off above on
    f = font_b64()
    def frame(y, on):
        fill, txt, cx, tx = ('#f29a12', 'on', 42, 20) if on else ('#999', 'off', 10, 32)
        return (f'<rect x="0" y="{y}" width="52" height="20" rx="10" fill="{fill}"/>'
                f'<circle cx="{cx}" cy="{y + 10}" r="10" fill="url(#k)" stroke="#555"/>'
                f'<text x="{tx}" y="{y + 13}" font-size="7" text-anchor="middle" '
                f'style="font-family:M;fill:#fff;text-transform:uppercase">{txt}</text>')
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="52" height="40"><style>@font-face{font-family:M;'
            f'src:url(data:font/ttf;base64,{f})}}</style><defs><linearGradient id="k" x1="0" y1="0" x2="0" y2="1">'
            '<stop offset="0" stop-color="#fff"/><stop offset="1" stop-color="#999"/></linearGradient></defs>'
            + frame(0, False) + frame(20, True) + '</svg>')


def render():
    from playwright.sync_api import sync_playwright
    jobs = [('livecut_bg', svg(None, (0, 0, W, H), True), (W, H)), ('livecut_knob', knob_svg(), (12, 12)),
            ('livecut_switch', switch_svg(), (52, 40))]
    for g, rect in GROUPS.items():
        jobs.append(('livecut_' + g, svg(g, rect, False), rect[2:]))
    with sync_playwright() as p:
        b = p.chromium.launch()
        for name, markup, (w, h) in jobs:
            for scale, suffix in ((1, ''), (2, '_2.0x')):
                pg = b.new_page(viewport={'width': w, 'height': h}, device_scale_factor=scale)
                pg.set_content(f'<body style="margin:0;background:transparent">{markup}</body>')
                pg.wait_for_timeout(300)
                pg.screenshot(path=os.path.join(RES, f'{name}{suffix}.png'), omit_background=True)
                pg.close()
        b.close()


def attrs(**kw):
    return ' '.join(f'{k.replace("_", "-")}={quoteattr(str(v))}' for k, v in kw.items())


def view(cls, x, y, w, h, indent, **kw):
    return '\t' * indent + f'<view {attrs(**{"class": cls, "origin": f"{x}, {y}", "size": f"{w}, {h}"}, **kw)}/>\n'


def controls(group, ox, oy, indent):
    out = ''
    for kind, x, y, tag, name, g in ITEMS:
        if g != group:
            continue
        x, y = x - ox, y - oy
        tip = HELP[tag]
        if kind == S:
            out += view('CTextEdit', x + 8, y + 3, 72, 14, indent, control_tag=tag, tooltip=tip, **TEXT)
            out += view('CControl', x + 86, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepMinus')
            out += view('CControl', x + 109, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepPlus')
        elif kind == L:
            out += view('CTextEdit', x + 55, y + 11, 75, 14, indent, control_tag=tag, tooltip=tip, **TEXT)
            out += view('CSlider', x, y, 150, 12, indent, control_tag=tag, tooltip=tip, handle_bitmap='knob', transparent='true',
                        draw_back='false', draw_frame='false', draw_value='false', orientation='horizontal',
                        mode='free click', wants_focus='false', zoom_factor='10', wheel_inc_value='0.05')
        else:
            out += view('COnOffButton', x + 44, y, 52, 20, indent, control_tag=tag, tooltip=tip, bitmap='switch',
                        transparent='true')
    return out


TEXT = dict(font='value', font_color='ink', transparent='true', style_no_frame='true', style_no_draw='true',
            text_alignment='center', text_inset='0, 0', immediate_text_change='false')


def write_uidesc():
    tags = {}
    import re
    src = open(os.path.join(RES, 'editor.uidesc'), encoding='utf-8').read()
    if src.lstrip().startswith('{'):  # first run: take the tag numbers from the old JSON file
        blk = src[src.index('"control-tags"'):]
        blk = blk[:blk.index('}')]
        tags = {k: v for k, v in re.findall(r'"(\w+)": "(\d+)"', blk)}
    else:
        tags = dict(re.findall(r'<control-tag name="(\w+)" tag="(\d+)"/>', src))
    used = {i[3] for i in ITEMS} | {'CutProc'}
    o = ['<?xml version="1.0" encoding="UTF-8"?>\n<vstgui-ui-description version="1">\n\t\t<bitmaps>\n']
    for n in ['bg', 'knob', 'switch'] + list(GROUPS):
        o.append(f'\t\t\t<bitmap name="{n}" path="livecut_{n}.png"/>\n')
    o.append('\t\t</bitmaps>\n\t\t<fonts>\n\t\t\t<font name="value" font-name="Michroma" size="7"/>\n'
             '\t\t\t<font name="gear" font-name="Symbola" size="10"/>\n\t\t</fonts>\n'
             '\t\t<colors>\n\t\t\t<color name="ink" rgba="#111111ff"/>\n\t\t\t<color name="white" rgba="#ffffffff"/>\n'
             '\t\t</colors>\n\t\t<control-tags>\n')
    for k in sorted(used, key=lambda k: int(tags[k])):
        o.append(f'\t\t\t<control-tag name="{k}" tag="{tags[k]}"/>\n')
    o.append('\t\t</control-tags>\n')
    o.append(f'\t<template name="editor" class="CViewContainer" size="{W}, {H}" bitmap="bg" '
             'background_color="white" transparent="false">\n'.replace('background_color', 'background-color'))
    o.append(controls(None, 0, 0, 2))
    for g, (x, y, w, h) in GROUPS.items():
        o.append(view('CViewContainer', x, y, w, h, 2, custom_view_name={
            'cutproc11': 'CutProc11Container', 'warpcut': 'WarpCutContainer', 'sqpusher': 'SqPusherContainer',
            'beataccent': 'BeatAccentContainer', 'motif': 'MotifVariationContainer',
            'call': 'CallResponseContainer'}[g], bitmap=g, transparent='true').replace('/>', '>') )
        o.append(controls(g, x, y, 3))
        o.append('\t\t</view>\n')
    x, y, w, h = CUTVIS
    o.append(view('CLayeredViewContainer', x, y, w, h, 2, transparent='true').replace('/>', '>'))
    for row in (10, 20, 30):
        for col in range(10, 120, 10):
            o.append(view('CControl', col, row, 10, 10, 3, control_tag='CutProc', custom_view_name='CutVisBox'))
    o.append('\t\t</view>\n')
    o.append(view('COptionMenu', W - 30, H - 30, 20, 20, 2, custom_view_name='SetupMenu', transparent='true',
                  style_no_draw='true', style_no_text='true', font='gear', menu_popup_style='false',
                  menu_check_style='false', max_value='6'))
    o.append('\t</template>\n</vstgui-ui-description>\n')
    open(os.path.join(RES, 'editor.uidesc'), 'w', encoding='utf-8').write(''.join(o))


if __name__ == '__main__':
    write_uidesc()
    render()
