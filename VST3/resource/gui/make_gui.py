#!/usr/bin/env python3
"""Writes editor.uidesc: the whole window is vector controls and Exo 2 text, no images.

Run from anywhere:  python3 -I make_gui.py
Font: ../Exo2-*.ttf (OFL).
Edit COLS below to change the layout: columns of cards, a card is a list of rows, positions are computed.
"""
import os
from xml.sax.saxutils import quoteattr

HERE = os.path.dirname(os.path.abspath(__file__))
RES = os.path.dirname(HERE)
W, H = 1030, 580  # fits a 10" MacBook Air (1280x800 points) at 100 % zoom
PAD, CW, GAP = 20, 234, 18  # outer margin, column width, space between columns
TOP, CARD_GAP, ROW = 53, 12, 26  # first card y, space between cards, row pitch

# row kinds: stepper = list menu with - and +, slider, switch, range = two thumbs bound to a Min and a Max parameter
S, L, T, R = 'stepper', 'slider', 'switch', 'range'
# card: key, title, dot colour, is a cut style (gets the fade, ACTIVE badge and "i"), rows (kind, label, tag[, max tag])
COLS = [
    ('GLOBAL', [
        ('timing', 'TIMING', '9aa8bd', False, [
            (S, 'CutProc', 'CutProc'), (S, 'SubDiv', 'SubDiv'), (S, 'Seed', 'Seed'),
            (R, 'Phrase', 'MinPhrase', 'MaxPhrase'), (L, 'Fade', 'Fade'), (L, 'Duty', 'Duty'),
            (L, 'FillDuty', 'FillDuty')]),
        ('sound', 'SOUND', '9aa8bd', False, [
            (R, 'Amp', 'MinAmp', 'MaxAmp'), (R, 'Pan', 'MinPan', 'MaxPan'),
            (R, 'Pitch', 'MinPitch', 'MaxPitch'), (L, 'Reverse', 'Reverse')])]),
    ('REPEATERS', [
        ('cutproc11', 'CUTPROC11', '58d68d', True, [
            (R, 'Repeats', 'CutProc11MinRepeat', 'CutProc11MaxRepeat'), (L, 'Stutter', 'CutProc11Stutter'),
            (L, 'Area', 'CutProc11Area')]),
        ('warpcut', 'WARPCUT', '64dfdf', True, [
            (L, 'Straight', 'WarpCutStraight'), (L, 'Regular', 'WarpCutRegular'),
            (L, 'Ritard', 'WarpCutRitard'), (L, 'Speed', 'WarpCutSpeed')]),
        ('sqpusher', 'SQPUSHER', 'f06292', True, [(L, 'Activity', 'SQPusherActivity')]),
        ('freeze', 'FREEZE', 'f6b26b', True, [
            (S, 'Hold', 'FreezeHold'), (L, 'Decay', 'FreezeDecay'), (L, 'Shorten', 'FreezeShorten')])]),
    ('RHYTHM & SPLITTERS', [
        ('euclid', 'EUCLID', 'bb8fce', True, [(S, 'Hits', 'EuclidHits'), (S, 'Rotate', 'EuclidRotation')]),
        ('beataccent', 'BEAT ACCENT', '76a5af', True, [
            (L, 'Accent', 'BeatAccentStrength'), (L, 'Syncope', 'BeatAccentSyncopation'),
            (L, 'Depth', 'BeatAccentDepth')]),
        ('motif', 'MOTIF + VARIATION', 'f6b26b', True, [
            (S, 'Length', 'MotifLength'), (L, 'Variation', 'MotifVariationAmount'),
            (S, 'Repeats', 'MotifRepeatCount')]),
        ('call', 'CALL + RESPONSE', '4dd0e1', True, [
            (S, 'Length', 'CallPatternLength'), (S, 'Every', 'CallAlternateEvery'),
            (L, 'Change', 'CallResponseChange')])]),
    ('SCATTER & EFFECTS', [
        ('scatter', 'SCATTER', 'e57373', True, [(L, 'Spread', 'ScatterSpread'), (S, 'Grain', 'ScatterGrain')]),
        ('crusher', 'BITCRUSHER', '9aa8bd', False, [
            (T, 'Crusher', 'Crusher'), (R, 'Bits', 'CrusherMinBits', 'CrusherMaxBits'),
            (R, 'Freq', 'CrusherMinFreq', 'CrusherMaxFreq')]),
        ('comb', 'COMB FILTER', '9aa8bd', False, [
            (T, 'Comb', 'Comb'), (S, 'Type', 'CombType'), (L, 'Feedback', 'CombFeedback'),
            (R, 'Delay', 'CombMinDelay', 'CombMaxDelay')])]),
]
# key -> (title, dot, cut style, rows, x, y, w, h); every card is a container with its own rows
CARDS = {}
for ci, (_, cards) in enumerate(COLS):
    y = TOP
    for key, title, dot, algo, rows in cards:
        h = 36 + ROW * len(rows)
        CARDS[key] = (title, dot, algo, rows, PAD + ci * (CW + GAP), y, CW, h)
        y += h + CARD_GAP
# the cut styles, in CutProc menu order; the fade container of each is looked up by the delegate
GROUPS = {k: v[4:] for k, v in CARDS.items() if v[2]}
# the CutProc menu order; the delegate's ACTIVE badges and fade containers use these positions
ORDER = ['cutproc11', 'warpcut', 'sqpusher', 'beataccent', 'motif', 'call', 'euclid', 'freeze', 'scatter']
assert sorted(ORDER) == sorted(GROUPS)
ITEMS = [(r[0], 0, 0, r[2]) + tuple(r[3:]) for v in CARDS.values() for r in v[3]]
ITEMS += [(R, 0, 0, r[3]) for v in CARDS.values() for r in v[3] if r[0] == R]  # the Max tags of ranges



# hover text per control tag; the first group is from LiveCut Enhanced, the cut styles after it come from the source
HELP = {
    'CutProc': 'Cutting style. CutProc11: classic repeats with stutters. WarpCut: repeats that speed up or slow down. '
               'SQPusher: Squarepusher-style fills. Beat Accent, Motif + Variation and Call + Response split beats. '
               'Euclid: evenly spread hits that restart the start of the bar. Freeze: repeats that fade out. Scatter: replays random parts of the bar.',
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
    'ScatterSpread': 'How far back in the bar a slice may be taken from (0 = always the start of the bar, 100 = anywhere that is already recorded).',
    'ScatterGrain': 'Slice length: 1 = one beat, 2 = half a beat, 3 = a quarter, 4 = an eighth of a beat. Never shorter than one SubDiv step.',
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
assert {r[2] for v in CARDS.values() for r in v[3]} | {r[3] for v in CARDS.values() for r in v[3] if r[0] == R} <= set(HELP)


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
ALGO['scatter'] = ('Scatter - re-play the bar out of order.\n'
                   'The first slice of the bar is live input. Every following slice repeats a random part of what was '
                   'already played in this bar, snapped to the SubDiv grid.\n'
                   'Spread: how far back it may reach (0 = always the start of the bar).\n'
                   'Grain: slice length, 1 beat down to 1/8 beat (never below one SubDiv step).\n'
                   'Pan / Pitch: the live slice uses Min, the scattered slices use Max.')
assert set(ALGO) == set(GROUPS), set(GROUPS) ^ set(ALGO)


COLORS = {'ink': '#111111', 'white': '#ffffff', 'cream': '#fbdca4', 'orange': '#f29a12', 'amber': '#ffc04a',
          'track': '#dddddd', 'edge': '#777777', 'grey': '#999999', 'card': '#faf7f1', 'title': '#7a5a1a'}
TEXT = dict(font='label', font_color='ink', transparent='true', style_no_frame='true', style_no_draw='true',
            text_alignment='right', text_inset='0, 0', immediate_text_change='false')
FIELD = dict(font='value', font_color='ink', back_color='cream', frame_color='edge', style_round_rect='true',
             round_rect_radius='4', text_alignment='center', text_inset='0, 0', immediate_text_change='false')
LABEL = dict(font='label', font_color='ink', transparent='true', style_no_frame='true', style_no_draw='true',
             text_inset='0, 0')
CONTAINER = {'cutproc11': 'CutProc11Container', 'warpcut': 'WarpCutContainer', 'sqpusher': 'SqPusherContainer',
             'beataccent': 'BeatAccentContainer', 'motif': 'MotifVariationContainer',
             'call': 'CallResponseContainer', 'euclid': 'EuclidContainer', 'freeze': 'FreezeContainer',
             'scatter': 'ScatterContainer'}


def attrs(**kw):
    return ' '.join(f'{k.replace("_", "-")}={quoteattr(str(v))}' for k, v in kw.items())


def view(cls, x, y, w, h, indent, **kw):
    return '\t' * indent + f'<view {attrs(**{"class": cls, "origin": f"{x}, {y}", "size": f"{w}, {h}"}, **kw)}/>\n'


def row(r, y, indent):
    """One row inside a card: label at x=10, control at x=78 (82 wide), value text at x=166."""
    kind, name, tag = r[:3]
    tip = HELP[tag] if len(r) < 4 else HELP[tag] + '\n' + HELP[r[3]]
    out = view('CTextLabel', 10, y + 3, 62, 14, indent, title=name.upper(), text_alignment='left', **LABEL)
    if kind == S:  # the field takes the value column too; the cut style list is the longest text
        out += view('COptionMenu', 78, y, 100, 20, indent, control_tag=tag, tooltip=tip,
                    **dict(FIELD, menu_popup_style='false', menu_check_style='false'))
        out += view('CControl', 181, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepMinus')
        out += view('CControl', 203, y, 20, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='StepPlus')
    elif kind == L:
        out += view('CSlider', 78, y + 5, 82, 10, indent, control_tag=tag, tooltip=tip, transparent='false',
                    draw_back='true', draw_frame='true', draw_value='true', draw_back_color='track',
                    draw_frame_color='edge', draw_value_color='amber', orientation='horizontal', mode='free click',
                    wants_focus='false', zoom_factor='10', wheel_inc_value='0.05')
        out += view('CTextEdit', 166, y + 3, 58, 14, indent, control_tag=tag, tooltip=tip, **TEXT)
    elif kind == T:
        out += view('CControl', 78, y, 52, 20, indent, control_tag=tag, tooltip=tip, custom_view_name='Switch')
    else:  # the Max parameter's control sits hidden under the slider, which drives both
        out += view('CControl', 78, y + 3, 146, 14, indent, control_tag=tag, tooltip=tip, custom_view_name='RangeLo')
        out += view('CControl', 78, y + 3, 1, 1, indent, control_tag=r[3], custom_view_name='RangeHi',
                    mouse_enabled='false')
    return out


def card(key, indent):
    title, dot, algo, rows, x, y, w, h = CARDS[key]
    kw = dict(custom_view_name=CONTAINER[key]) if algo else {}
    o = view('CViewContainer', x, y, w, h, indent, background_color='card', transparent='false', **kw)
    o = o.replace('/>', '>')
    i = indent + 1
    o += view('CView', 10, 13, 9, 9, i, custom_view_name='Dot_' + dot)
    o += view('CTextLabel', 24, 11, 130, 14, i, title=title, text_alignment='left', **dict(LABEL, font='head'))
    if algo:
        idx = ORDER.index(key)
        o += view('CView', w - 30, 8, 20, 20, i, custom_view_name='AlgoInfo_' + key, tooltip=ALGO[key])
        o += view('CView', w - 88, 11, 54, 14, i, custom_view_name=f'ActiveBadge_{idx}')
    for n, r in enumerate(rows):
        o += row(r, 33 + ROW * n, i)
    return o + '\t' * indent + '</view>\n'


def write_uidesc():
    import re
    src = open(os.path.join(RES, 'editor.uidesc'), encoding='utf-8').read()
    tags = dict(re.findall(r'<control-tag name="(\w+)" tag="(\d+)"/>', src))
    used = {i[3] for i in ITEMS}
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
    for ci, (title, _) in enumerate(COLS):
        x = PAD + ci * (CW + GAP)
        o.append(view('CTextLabel', x, 18, CW, 16, 2, title=title, text_alignment='left',
                      **dict(LABEL, font='head', font_color='title')))
        o.append(view('CViewContainer', x, 39, CW, 2, 2, background_color='orange', transparent='false'))
    for key in CARDS:
        o.append(card(key, 2))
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
