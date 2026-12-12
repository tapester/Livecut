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
W, H = 1030, 510
A, B, D, C = 20, 280, 540, 790  # columns: global, cut, cut styles, effects

# kind, x, y, control tag, label, group (None = main background)
S, L, T = 'stepper', 'slider', 'switch'
ITEMS = [
    (S, A, 64, 'CutProc', 'cutproc', None), (S, A, 88, 'SubDiv', 'subdiv', None), (S, A, 112, 'Seed', 'seed', None),
    (S, A, 136, 'MinPhrase', 'minphrs', None), (S, A, 160, 'MaxPhrase', 'maxphrs', None),
    (L, A, 190, 'Fade', 'fade', None),
    (L, A, 224, 'MinAmp', 'minamp', None), (L, A, 252, 'MaxAmp', 'maxamp', None),
    (L, A, 286, 'MinPan', 'minpan', None), (L, A, 314, 'MaxPan', 'maxpan', None),
    (L, A, 348, 'MinPitch', 'minpitch', None), (L, A, 376, 'MaxPitch', 'maxpitch', None),
    (L, A, 410, 'Duty', 'duty', None), (L, A, 438, 'FillDuty', 'fillduty', None),
    (S, B, 64, 'CutProc11MinRepeat', 'minrep', 'cutproc11'), (S, B, 88, 'CutProc11MaxRepeat', 'maxrep', 'cutproc11'),
    (L, B, 116, 'CutProc11Stutter', 'stutter', 'cutproc11'), (L, B, 144, 'CutProc11Area', 'area', 'cutproc11'),
    (L, B, 204, 'WarpCutStraight', 'straight', 'warpcut'), (L, B, 232, 'WarpCutRegular', 'regular', 'warpcut'),
    (L, B, 260, 'WarpCutRitard', 'ritard', 'warpcut'), (L, B, 288, 'WarpCutSpeed', 'speed', 'warpcut'),
    (L, B, 344, 'SQPusherActivity', 'activity', 'sqpusher'),
    (S, B, 398, 'EuclidHits', 'hits', 'euclid'), (S, B, 422, 'EuclidRotation', 'rotate', 'euclid'),
    (S, D, 408, 'FreezeHold', 'hold', 'freeze'), (L, D, 436, 'FreezeDecay', 'decay', 'freeze'),
    (L, D, 466, 'FreezeShorten', 'shorten', 'freeze'),
    (L, B, 450, 'Reverse', 'reverse', None),
    (L, D, 64, 'BeatAccentStrength', 'accent', 'beataccent'), (L, D, 92, 'BeatAccentSyncopation', 'syncope', 'beataccent'),
    (L, D, 120, 'BeatAccentDepth', 'depth', 'beataccent'),
    (S, D, 182, 'MotifLength', 'length', 'motif'), (L, D, 210, 'MotifVariationAmount', 'variation', 'motif'),
    (S, D, 238, 'MotifRepeatCount', 'repeats', 'motif'),
    (S, D, 292, 'CallPatternLength', 'length', 'call'), (S, D, 316, 'CallAlternateEvery', 'every', 'call'),
    (L, D, 344, 'CallResponseChange', 'change', 'call'),
    (T, C, 64, 'Crusher', 'crusher', None),
    (L, C, 96, 'CrusherMinBits', 'minbits', None), (L, C, 124, 'CrusherMaxBits', 'maxbits', None),
    (L, C, 158, 'CrusherMinFreq', 'minfreq', None), (L, C, 186, 'CrusherMaxFreq', 'maxfreq', None),
    (T, C, 232, 'Comb', 'comb', None), (S, C, 256, 'CombType', 'type', None),
    (L, C, 284, 'CombFeedback', 'feedback', None), (L, C, 318, 'CombMinDelay', 'mindelay', None),
    (L, C, 346, 'CombMaxDelay', 'maxdelay', None),
]
# text, centre x, baseline y, group
HEADS = [
    ('global', A + 110, 56, None), ('cutproc11', B + 110, 56, 'cutproc11'), ('warpcut', B + 110, 196, 'warpcut'),
    ('sqpusher', B + 110, 336, 'sqpusher'), ('euclid', B + 110, 386, 'euclid'), ('freeze', D + 110, 392, 'freeze'), ('beat accent', D + 110, 56, 'beataccent'),
    ('motif + variation', D + 110, 174, 'motif'), ('call + response', D + 110, 284, 'call'),
    ('bitcrusher', C + 110, 56, None), ('comb', C + 110, 226, None),
]
# name -> container rect (x, y, w, h); the cut styles fade when not selected
GROUPS = {
    'cutproc11': (B - 5, 44, 230, 134), 'warpcut': (B - 5, 180, 230, 144), 'sqpusher': (B - 5, 326, 230, 50), 'euclid': (B - 5, 376, 230, 74), 'freeze': (D - 5, 382, 230, 122),
    'beataccent': (D - 5, 44, 230, 108), 'motif': (D - 5, 154, 230, 106), 'call': (D - 5, 262, 230, 116),
}


# hover text per control tag; the first group is from LiveCut Enhanced, the cut styles after it come from the source
HELP = {
    'CutProc': 'Cutting style. CutProc11: classic repeats with stutters. WarpCut: repeats that speed up or slow down. '
               'SQPusher: Squarepusher-style fills. Beat Accent, Motif + Variation and Call + Response split beats. '
               'Euclid: evenly spread hits that restart the start of the bar. Freeze: repeats that fade out.',
    'SubDiv': 'Number of subdivisions per bar - the rhythmic grid Livecut cuts to. Higher values slice the audio finer.',
    'Seed': 'Seed for the random generator. The same seed replays the same sequence of cutting decisions.',
    'Fade': 'Fade in/out applied to every cut, in milliseconds. Longer fades soften the clicks at cut boundaries.',
    'MinPhrase': 'Shortest phrase length, in bars. A new cutting pattern is chosen for every phrase.',
    'MaxPhrase': 'Longest phrase length, in bars. A new cutting pattern is chosen for every phrase.',
    'Duty': 'How much of each repeat slot is played. Below 100% leaves gaps of silence between repeats, like a gate.',
    'FillDuty': 'Same as Duty, but for fills - the ornament cuts placed towards the end of a phrase.',
    'MinAmp': 'Lower bound for the random loudness of each cut.',
    'MaxAmp': 'Upper bound for the random loudness of each cut.',
    'MinPan': 'Lower bound for the random stereo position of each cut (-100 = left, +100 = right). Beat Accent, Motif and Call + Response use Min for plain cuts and Max for the second half of a split, a mutated beat or a response bar.',
    'MaxPan': 'Upper bound for the random stereo position of each cut (-100 = left, +100 = right). Beat Accent, Motif and Call + Response use Min for plain cuts and Max for the second half of a split, a mutated beat or a response bar.',
    'MinPitch': 'Lower bound for the random pitch shift of each cut, in cents (100 cents = 1 semitone). Beat Accent, Motif and Call + Response use Min for plain cuts and Max for the second half of a split, a mutated beat or a response bar.',
    'MaxPitch': 'Upper bound for the random pitch shift of each cut, in cents (100 cents = 1 semitone). Beat Accent, Motif and Call + Response use Min for plain cuts and Max for the second half of a split, a mutated beat or a response bar.',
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
    'Reverse': 'Chance that a cut plays backwards. The first cut of each block is live input and stays forward.',
    'BeatAccentDepth': 'How much quieter the weak beats and the second halves of split beats are than the strong beats (0 = no difference, 100 = -18 dB).',
    'FreezeHold': 'Length of one frozen block in beats (1-4). The first slice is caught and repeated until the block is full.',
    'FreezeDecay': 'How much quieter each repeat is than the one before (0 = same level, 100 = -12 dB per repeat).',
    'FreezeShorten': 'How much shorter each repeat is than the one before (0 = all equal, 100 = repeats shrink quickly into a roll).',
    'EuclidHits': 'Number of hits spread as evenly as possible over the steps of a bar (1-16). Each hit restarts the beginning of the bar.',
    'EuclidRotation': 'Shifts the Euclid pattern forward by this many steps (0-15).',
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


# hover text of the round "i" next to each algorithm heading: what it does and what its controls mean
ALGO = {
    'cutproc11': 'CutProc11 - classic BBCut jungle cutter.\n'
                 'Each phrase is built from blocks. A block repeats one slice of the loop a few times, and towards the '
                 'end of a phrase it can break into a fast stutter roll.\n'
                 'MinRep / MaxRep: fewest / most repeats per block (0-4).\n'
                 'Stutter: chance of a stutter near the end of a phrase.\n'
                 'Area: how much of the phrase end is open to stutters.',
    'warpcut': 'WarpCut - repeats that change speed.\n'
               'Every repeat is shorter than the one before (accelerating stutter) or longer (slowing roll), '
               'following a geometric curve.\n'
               'Straight: chance a block plays without warping.\n'
               'Regular: chance of evenly spaced repeats.\n'
               'Ritard: chance the warp slows down instead of speeding up.\n'
               'Speed: warp factor, lower = stronger speed-up or slow-down.',
    'sqpusher': 'SQPusher - Squarepusher-style breakbeat cutting.\n'
                'Cuts land on irregular quaver positions, are sometimes doubled into semiquavers, and the last bar of a '
                'phrase can turn into a dense fill that alternates between slices.\n'
                'Activity: how often fills and doubled cuts are chosen.\n'
                'FillDuty (global) gates the fill cuts. Pan and Pitch ranges apply per cut.',
    'euclid': 'Euclid - hits spread evenly over the bar.\n'
              'Hits are placed as evenly as possible on the SubDiv steps of a bar (5 on 16 steps, 3 on 8 ...). '
              'Each hit restarts the beginning of the bar; the first cut is the live input.\n'
              'Hits: number of hits (1-16).\n'
              'Rotate: shifts the pattern forward by 0-15 steps.\n'
              'Pan / Pitch: first cut uses Min, the restarts use Max.',
    'beataccent': 'Beat Accent - splits beats and shapes their loudness.\n'
                  'The loop keeps its order. Strong beats (1 and 3) and weak beats (2 and 4) may be cut in two halves.\n'
                  'Accent: chance a strong beat is split.\n'
                  'Syncope: chance a weak beat is split.\n'
                  'Depth: how much quieter weak beats and second halves are than strong beats (0 to -18 dB).\n'
                  'Pan / Pitch: strong beats use Min, weak beats and second halves use Max.',
    'motif': 'Motif + Variation - a rhythm that develops.\n'
             'A random pattern of split and whole beats (the motif) repeats, then gets varied. '
             'The pattern keeps running across phrases.\n'
             'Length: motif length in beats (1-8).\n'
             'Repeats: how often it plays unchanged before a variation (1-8).\n'
             'Variation: chance each beat flips between split and whole.\n'
             'Pan / Pitch: changed beats and second halves use Max.',
    'call': 'Call + Response - a dialogue between two patterns.\n'
            'A call pattern alternates with a response that differs from it in some beats. '
            'It keeps alternating across phrases.\n'
            'Length: pattern length in beats (1-8).\n'
            'Every: bars before it switches between call and response (1-8).\n'
            'Change: chance a response beat differs from the call.\n'
            'Pan / Pitch: call uses Min, response uses Max.',
    'freeze': 'Freeze - hold a slice and let it fade.\n'
              'The first slice of a block is caught and repeated until the block is full, each repeat quieter and '
              'optionally shorter.\n'
              'Hold: block length in beats (1-4).\n'
              'Decay: loudness lost per repeat, up to -12 dB.\n'
              'Shorten: how fast the repeats shrink; high values end in a roll.\n'
              'Pan / Pitch: glide from Min to Max over the repeats.',
}
assert set(ALGO) == set(GROUPS), set(GROUPS) ^ set(ALGO)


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
            out += view('COptionMenu', x, y, 84, 20, indent, control_tag=tag,
                        tooltip=tip, **dict(FIELD, menu_popup_style='false', menu_check_style='false'))
            out += view('CControl', x + 88, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepMinus')
            out += view('CControl', x + 110, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepPlus')
            out += view('CTextLabel', x + 136, y + 3, 84, 14, indent, title=label, text_alignment='left', **LABEL)
        elif kind == L:
            out += view('CSlider', x, y, 150, 12, indent, control_tag=tag, tooltip=tip, transparent='false',
                        draw_back='true', draw_frame='true', draw_value='true', draw_back_color='track',
                        draw_frame_color='edge', draw_value_color='amber', orientation='horizontal', mode='free click',
                        wants_focus='false', zoom_factor='10', wheel_inc_value='0.05')
            out += view('CTextEdit', x + 25, y + 13, 100, 14, indent, control_tag=tag, tooltip=tip, **TEXT)
            out += view('CTextLabel', x + 158, y - 1, 72, 14, indent, title=label, text_alignment='left', **LABEL)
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
    o = ['<?xml version="1.0" encoding="UTF-8"?>\n<vstgui-ui-description version="1">\n'
         '\t<bitmaps>\n\t\t<bitmap name="help" path="livecut_help.png"/>\n'
         + '\t</bitmaps>\n\t<fonts>\n'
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
            'call': 'CallResponseContainer', 'euclid': 'EuclidContainer', 'freeze': 'FreezeContainer'}[g], transparent='true').replace('/>', '>'))
        o.append(heads(g, x, y, 3) + controls(g, x, y, 3))
        o.append(view('CView', w - 24, 2, 20, 20, 3, custom_view_name='AlgoInfo_' + g, tooltip=ALGO[g]))
        o.append('\t\t</view>\n')
    o.append(view('CView', W - 80, H - 30, 44, 20, 2, custom_view_name='HelpButton', tooltip='Show the algorithm overview'))
    o.append(view('CTextLabel', W - 30, H - 30, 20, 20, 2, title='\u2026', text_alignment='center',
                  **dict(LABEL, font='head')))
    o.append(view('COptionMenu', W - 30, H - 30, 20, 20, 2, custom_view_name='SetupMenu', transparent='true',
                  style_no_draw='true', style_no_text='true', font='value', menu_popup_style='false',
                  menu_check_style='false', max_value='6', tooltip='Window zoom'))
    o.append('\t</template>\n</vstgui-ui-description>\n')
    open(os.path.join(RES, 'editor.uidesc'), 'w', encoding='utf-8').write(''.join(o))


if __name__ == '__main__':
    write_uidesc()
