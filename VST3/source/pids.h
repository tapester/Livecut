/*
 This file is part of Livecut
 Copyright 2004 by Remy Muller.
 VST3 SDK Adaption by Arne Scheffler
 
 Livecut can be redistributed and/or modified under the terms of the
 GNU General Public License, as published by the Free Software Foundation;
 either version 2 of the License, or (at your option) any later version.
 
 Livecut is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.
 
 You should have received a copy of the GNU General Public License
 along with Livecut; if not, visit www.gnu.org/licenses or write to the
 Free Software Foundation, Inc., 59 Temple Place, Suite 330,
 Boston, MA 02111-1307 USA
 */

#pragma once

#include "paramdesc.h"
#include "pluginterfaces/vst/vsttypes.h"

#include <array>
#include <utility>

//------------------------------------------------------------------------
namespace Livecut {

using Steinberg::Vst::ParamID;

static constexpr const uint32_t StateIdentifier = 'lvct';

//------------------------------------------------------------------------
enum class ParameterID
{
	CutProc,
	SubDiv,
	Seed,
	Fade,
	MinAmp,
	MaxAmp,
	MinPan,
	MaxPan,
	MinPitch,
	MaxPitch,
	Duty,
	FillDuty,
	MinPhrase,
	MaxPhrase,
	CutProc11MinRepeat,
	CutProc11MaxRepeat,
	CutProc11Stutter,
	CutProc11Area,
	WarpCutStraight,
	WarpCutRegular,
	WarpCutRitard,
	WarpCutSpeed,
	SQPusherActivity,
	Crusher,
	CrusherMinBits,
	CrusherMaxBits,
	CrusherMinFreq,
	CrusherMaxFreq,
	Comb,
	CombType,
	CombFeedback,
	CombMinDelay,
	CombMaxDelay,
	Bypass,
	CutCount,
	BlockCount,
	BeatAccentStrength,
	BeatAccentSyncopation,
	MotifLength,
	MotifVariationAmount,
	MotifRepeatCount,
	CallPatternLength,
	CallResponseChange,
	CallAlternateEvery,
	Reverse,
	BeatAccentDepth,
	EuclidHits,
	EuclidRotation,
	FreezeHold,
	FreezeDecay,
	FreezeShorten,
	ScatterSpread,
	ScatterGrain,
	ParameterCount
};

//------------------------------------------------------------------------
inline constexpr ParamID paramID (ParameterID p)
{
	return static_cast<ParamID> (p);
}

// {min, max} pairs: the min value must never exceed its max
static constexpr std::array<std::pair<ParameterID, ParameterID>, 8> MinMaxPairs = {{
    {ParameterID::MinPhrase, ParameterID::MaxPhrase},
    {ParameterID::MinAmp, ParameterID::MaxAmp},
    {ParameterID::MinPan, ParameterID::MaxPan},
    {ParameterID::MinPitch, ParameterID::MaxPitch},
    {ParameterID::CutProc11MinRepeat, ParameterID::CutProc11MaxRepeat},
    {ParameterID::CrusherMinBits, ParameterID::CrusherMaxBits},
    {ParameterID::CrusherMinFreq, ParameterID::CrusherMaxFreq},
    {ParameterID::CombMinDelay, ParameterID::CombMaxDelay}}};

//------------------------------------------------------------------------
static const constexpr std::array<uint32_t, 9> SubDivValues = {2, 4, 6, 8, 12, 16, 24, 32, 64};
static const constexpr std::array<const char16_t*, 9> SubDivValueStrings = {
    u"2", u"4", u"6", u"8", u"12", u"16", u"24", u"32", u"64"};

static const constexpr std::array<const char16_t*, 9> CutProcStrings = {u"CutProc11", u"WarpCut",
    u"SQPusher", u"Beat Accent", u"Motif + Variation", u"Call + Response", u"Euclid", u"Freeze", u"Scatter"};

static const constexpr std::array<const char16_t*, 2> CombTypeStrings = {u"FeedFwd", u"FeedBack"};

//------------------------------------------------------------------------
static constexpr std::array<ParamDesc, paramID (ParameterID::ParameterCount)>
    parameterDescriptions = {{
        {u"CutProc",
         0.,
         [] (auto v) { return normalizedToSteps<double> (8, 0, v); },
         {StepCount {8}},
         CutProcStrings.data ()},
        {u"SubDiv",
         0.25, // 6
         [] (auto v) {
	         return static_cast<double> (
	             SubDivValues[normalizedToSteps (SubDivValues.size () - 1, 0, v)]);
         },
         {StepCount {SubDivValues.size () - 1, 0}},
         SubDivValueStrings.data ()},
        {u"Seed",
         0.,
         [] (double v) { return normalizedToSteps<double> (15, 1, v); },
         {StepCount {15, 1}}},
        {u"Fade", 0., [] (auto v) { return v * 100.; }, {Range {0., 100.}}},
        {u"Min Amp", 1., [] (double v) { return v; }, {Range {0., 100.}}},
        {u"Max Amp", 1., [] (double v) { return v; }, {Range {0., 100.}}},
        {u"Min Pan", 0.4, [] (auto v) { return (v - 0.5) * 2.; }, {Range {-100., 100.}}},
        {u"Max Pan", 0.6, [] (auto v) { return (v - 0.5) * 2.; }, {Range {-100., 100.}}},
        {u"Min Pitch", 0.5, [] (auto v) { return (v - 0.5) * 4800.; }, {Range {-2400., 2400.}}},
        {u"Max Pitch", 0.5, [] (auto v) { return (v - 0.5) * 4800.; }, {Range {-2400., 2400.}}},
        {u"Duty", 1., [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Fill Duty", 1., [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Min Phrase",
         0.,
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); },
         {StepCount {7, 1}}},
        {u"Max Phrase",
         3. / 7., // 4 bars
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); },
         {StepCount {7, 1}}},
        {u"CutProc11 Min Repeat",
         0.,
         [] (auto v) { return normalizedToSteps<double> (4, 0, v); },
         {StepCount {4}}},
        {u"CutProc11 Max Repeat",
         0.2,
         [] (auto v) { return normalizedToSteps<double> (4, 0, v); },
         {StepCount {4}}},
        {u"CutProc11 Stutter", 0.8, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"CutProc11 Area", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"WarpCut Straight", 0.3, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"WarpCut Regular", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"WarpCut Ritard", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"WarpCut Speed",
         0.9,
         [] (auto v) { return normalizedToPlain (0.5, 0.999, v); },
         {Range {0., 100.}}},
        {u"SQPusher Activity", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Crusher", 0., [] (auto v) { return v > 0.5 ? 1. : 0.; }, {StepCount {1}}},
        {u"Crusher Min Bits",
         1.,
         [] (auto v) { return normalizedToSteps<double> (31, 1, v); },
         {StepCount {31, 1}}},
        {u"Crusher Max Bits",
         1.,
         [] (auto v) { return normalizedToSteps<double> (31, 1, v); },
         {StepCount {31, 1}}},
        {u"Crusher Min Freq", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Crusher Max Freq", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Comb", 0., [] (auto v) { return v > 0.5 ? 1. : 0.; }, {StepCount {1}}},
        {u"Comb Type",
         0.,
         [] (auto v) { return v > 0.5 ? 1. : 0.; },
         {StepCount {1}},
         CombTypeStrings.data ()},
        {u"Comb Feedback",
         0.5,
         [] (auto v) { return normalizedToPlain (0., 0.9, v); },
         {Range {0., 90.}}},
        {u"Comb Min Delay",
         0.2,
         [] (auto v) { return normalizedToPlain (1., 50., v); },
         {Range {1., 50.}}},
        {u"Comb Max Delay",
         0.2,
         [] (auto v) { return normalizedToPlain (1., 50., v); },
         {Range {1., 50.}}},
        {u"Bypass", 0., [] (auto v) { return v > 0.5 ? 1. : 0.; }, {StepCount {1}}},
        {u"CutCount", 0., [] (auto v) { return v; }, {Range {0., 1000.}}},
        {u"BlockCount", 0., [] (auto v) { return v; }, {Range {0., 1000.}}},
        {u"Accent Strength", 0.7, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Syncopation", 0.2, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Motif Length", 0.375,
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); }, {StepCount {7, 1}}},
        {u"Variation Amount", 0.25, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Repeat Count", 0.2,
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); }, {StepCount {7, 1}}},
        {u"Call Pattern Length", 0.375,
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); }, {StepCount {7, 1}}},
        {u"Response Change", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Alternate Every", 0.,
         [] (auto v) { return normalizedToSteps<double> (7, 1, v); }, {StepCount {7, 1}}},
        {u"Reverse", 0., [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Accent Depth", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Euclid Hits", 0.2667,
         [] (auto v) { return normalizedToSteps<double> (15, 1, v); }, {StepCount {15, 1}}},
        {u"Euclid Rotation", 0.,
         [] (auto v) { return normalizedToSteps<double> (15, 0, v); }, {StepCount {15}}},
        {u"Freeze Hold", 0.3333,
         [] (auto v) { return normalizedToSteps<double> (3, 1, v); }, {StepCount {3, 1}}},
        {u"Freeze Decay", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Freeze Shorten", 0.3, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Scatter Spread", 0.5, [] (auto v) { return v; }, {Range {0., 100.}}},
        {u"Scatter Grain", 0.3333,
         [] (auto v) { return normalizedToSteps<double> (3, 1, v); }, {StepCount {3, 1}}},
    }};

//------------------------------------------------------------------------
} // Livecut
