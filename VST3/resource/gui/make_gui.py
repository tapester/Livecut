#!/usr/bin/env python3
"""Writes editor.uidesc: the whole window is vector controls and Exo 2 text, no images.

Run from anywhere:  python3 -I make_gui.py
Font: ../Exo2-*.ttf (OFL).
Edit the ITEMS / HEADS / GROUPS tables below to change the layout.
"""
import os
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


COLORS = {'ink': '#111111', 'white': '#ffffff', 'cream': '#fbdca4', 'orange': '#f29a12', 'amber': '#ffc04a',
          'track': '#dddddd', 'edge': '#777777', 'grey': '#999999'}
TEXT = dict(font='value', font_color='ink', transparent='true', style_no_frame='true', style_no_draw='true',
            text_alignment='center', text_inset='0, 0', immediate_text_change='false')
FIELD = dict(font='value', font_color='ink', back_color='cream', frame_color='edge', style_round_rect='true',
             round_rect_radius='4', text_alignment='center', text_inset='0, 0', immediate_text_change='false')
LABEL = dict(font='label', font_color='ink', transparent='true', style_no_frame='true', style_no_draw='true',
             text_inset='0, 0')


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
        label = name.upper()
        if kind == S:
            out += view('CTextEdit', x, y, 84, 20, indent, control_tag=tag, tooltip=tip, **FIELD)
            out += view('CControl', x + 88, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepMinus')
            out += view('CControl', x + 110, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepPlus')
            out += view('CTextLabel', x + 136, y + 3, 84, 14, indent, title=label, text_alignment='left', **LABEL)
        elif kind == L:
            out += view('CSlider', x, y, 150, 12, indent, control_tag=tag, tooltip=tip, transparent='false',
                        draw_back='true', draw_frame='true', draw_value='true', draw_back_color='track',
                        draw_frame_color='edge', draw_value_color='amber', orientation='horizontal', mode='free click',
                        wants_focus='false', zoom_factor='10', wheel_inc_value='0.05')
            out += view('CTextEdit', x + 25, y + 13, 100, 14, indent, control_tag=tag, tooltip=tip, **TEXT)
            out += view('CTextLabel', x + 158, y + 6, 72, 14, indent, title=label, text_alignment='left', **LABEL)
        else:
            out += view('CControl', x + 44, y, 52, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='Switch')
            out += view('CTextLabel', x + 104, y + 3, 80, 14, indent, title=label, text_alignment='left', **LABEL)
    return out


def heads(group, ox, oy, indent):
    return ''.join(view('CTextLabel', cx - 110 - ox, base - 12 - oy, 220, 14, indent, title=t.upper(),
                        text_alignment='center', **dict(LABEL, font='head'))
                   for t, cx, base, g in HEADS if g == group)


def write_uidesc():
    import re
    src = open(os.path.join(RES, 'editor.uidesc'), encoding='utf-8').read()
    tags = dict(re.findall(r'<control-tag name="(\w+)" tag="(\d+)"/>', src))
    used = {i[3] for i in ITEMS} | {'CutProc'}
    o = ['<?xml version="1.0" encoding="UTF-8"?>\n<vstgui-ui-description version="1">\n\t<fonts>\n'
         '\t\t<font name="value" font-name="Exo 2" size="11"/>\n'
         '\t\t<font name="label" font-name="Exo 2" size="10"/>\n'
         '\t\t<font name="head" font-name="Exo 2" size="11" bold="true"/>\n\t</fonts>\n\t<colors>\n']
    o += [f'\t\t<color name="{k}" rgba="{v}ff"/>\n' for k, v in COLORS.items()]
    o.append('\t</colors>\n\t<control-tags>\n')
    for k in sorted(used, key=lambda k: int(tags[k])):
        o.append(f'\t\t<control-tag name="{k}" tag="{tags[k]}"/>\n')
    o.append('\t</control-tags>\n')
    o.append(f'\t<template name="editor" class="CViewContainer" size="{W}, {H}" '
             'background-color="white" transparent="false">\n')
    o.append(heads(None, 0, 0, 2) + controls(None, 0, 0, 2))
    for g, (x, y, w, h) in GROUPS.items():
        o.append(view('CViewContainer', x, y, w, h, 2, custom_view_name={
            'cutproc11': 'CutProc11Container', 'warpcut': 'WarpCutContainer', 'sqpusher': 'SqPusherContainer',
            'beataccent': 'BeatAccentContainer', 'motif': 'MotifVariationContainer',
            'call': 'CallResponseContainer'}[g], transparent='true').replace('/>', '>'))
        o.append(heads(g, x, y, 3) + controls(g, x, y, 3))
        o.append('\t\t</view>\n')
    x, y, w, h = CUTVIS
    o.append(view('CLayeredViewContainer', x, y, w, h, 2, transparent='true').replace('/>', '>'))
    for row in (10, 20, 30):
        for col in range(10, 120, 10):
            o.append(view('CControl', col, row, 10, 10, 3, control_tag='CutProc', custom_view_name='CutVisBox'))
    o.append('\t\t</view>\n')
    o.append(view('CTextLabel', W - 30, H - 30, 20, 20, 2, title='\u2026', text_alignment='center',
                  **dict(LABEL, font='head')))
    o.append(view('COptionMenu', W - 30, H - 30, 20, 20, 2, custom_view_name='SetupMenu', transparent='true',
                  style_no_draw='true', style_no_text='true', font='value', menu_popup_style='false',
                  menu_check_style='false', max_value='6', tooltip='Window zoom'))
    o.append('\t</template>\n</vstgui-ui-description>\n')
    open(os.path.join(RES, 'editor.uidesc'), 'w', encoding='utf-8').write(''.join(o))


if __name__ == '__main__':
    write_uidesc()
