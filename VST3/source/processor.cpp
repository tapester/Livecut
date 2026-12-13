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

#include "cids.h"
#include "processor.h"
#include "paramdesc.h"

#include "base/source/fstreamer.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"

using namespace Steinberg;

//------------------------------------------------------------------------
namespace Livecut {

//------------------------------------------------------------------------
struct LivecutProcessor::ParameterUpdater
{
	ParameterUpdater () noexcept = default;
	ParameterUpdater (ParamID parameterID) : parameterID (parameterID) {}

	void setParameterID (ParamID pID) noexcept { parameterID = pID; }

	void init (Vst::SampleRate sampleRate, double hertz = 60.) noexcept
	{
		updateInterval = static_cast<Vst::TSamples> (sampleRate / hertz);
		updateCountdown = 0;
	}

	inline void process (Vst::ParamValue currentValue, Vst::ProcessData& data) noexcept
	{
		assert (updateInterval > 0 && "update interval not set");
		if (reached (data.numSamples))
		{
			checkAndSendParameterUpdate (currentValue, data);
		}
	}

	template <typename Proc>
	inline void process (Vst::ParamValue currentValue, Vst::ProcessData& data, Proc func) noexcept
	{
		assert (updateInterval > 0 && "update interval not set");
		if (reached (data.numSamples))
		{
			checkAndSendParameterUpdate (func (lastValue, currentValue, updateInterval), data);
		}
	}

private:
	inline bool reached (int32 samples) noexcept
	{
		updateCountdown -= samples;
		if (updateCountdown <= 0)
		{
			updateCountdown += updateInterval;
			// if update interval is smaller than the processing block, make sure we don't underflow
			if (updateCountdown <= 0)
				updateCountdown = updateInterval;
			return true;
		}
		return false;
	}

	inline void checkAndSendParameterUpdate (Vst::ParamValue newValue,
	                                         Vst::ProcessData& data) noexcept
	{
		if (lastValue == newValue || data.outputParameterChanges == nullptr)
			return;
		int32 index;
		if (auto queue = data.outputParameterChanges->addParameterData (parameterID, index))
			queue->addPoint (0, newValue, index);
		lastValue = newValue;
	}

	Vst::ParamID parameterID {0};
	Vst::ParamValue lastValue {0};
	Vst::TSamples updateCountdown {0};
	Vst::TSamples updateInterval {0};
};

//------------------------------------------------------------------------
// LivecutProcessor
//------------------------------------------------------------------------
LivecutProcessor::LivecutProcessor ()
{
	//--- set the wanted controller for our processor
	setControllerClass (kLivecutControllerUID);
	for (auto index = 0u; index < parameters.size(); ++index)
		parameters[index] = parameterDescriptions[index].defaultNormalized;

	processContextRequirements.needTempo ()
	    .needProjectTimeMusic ()
	    .needTimeSignature ()
	    .needTransportState ();

	cutCountUpdater = std::make_unique<ParameterUpdater> (paramID (ParameterID::CutCount));
	blockCountUpdater = std::make_unique<ParameterUpdater> (paramID (ParameterID::BlockCount));
}

//------------------------------------------------------------------------
LivecutProcessor::~LivecutProcessor ()
{
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::initialize (FUnknown* context)
{
	tresult result = AudioEffect::initialize (context);
	if (result != kResultOk)
		return result;

	//--- create Audio IO ------
	addAudioInput (STR16 ("Stereo In"), Vst::SpeakerArr::kStereo);
	addAudioOutput (STR16 ("Stereo Out"), Vst::SpeakerArr::kStereo);

	return kResultOk;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::terminate ()
{
	return AudioEffect::terminate ();
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::setBusArrangements (SpeakerArrangement* inputs, int32 numIns,
                                                         SpeakerArrangement* outputs, int32 numOuts)
{
	// Livecut only supports Stereo
	if (numIns != numOuts || numIns != 1)
		return kResultFalse;
	if (inputs[0] != outputs[0] || inputs[0] != Vst::SpeakerArr::kStereo)
		return kResultFalse;
	return kResultTrue;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::setActive (TBool state)
{
	//--- called when the Plug-in is enable/disable (On/Off) -----
	return AudioEffect::setActive (state);
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::process (Vst::ProcessData& data)
{
	stateTransfer.accessTransferObject_rt ([&] (auto state) {
		for (auto index = 0u; index < paramID (ParameterID::ParameterCount); ++index)
		{
			updateKernelParameter (index, state[index]);
		}
	});
	if (data.inputParameterChanges)
	{
		int32 numParamsChanged = data.inputParameterChanges->getParameterCount ();
		for (int32 index = 0; index < numParamsChanged; index++)
		{
			if (auto* paramQueue = data.inputParameterChanges->getParameterData (index))
			{
				Vst::ParamValue value;
				int32 sampleOffset;
				int32 numPoints = paramQueue->getPointCount ();
				if (numPoints > 0 && paramQueue->getPoint (numPoints - 1, sampleOffset, value) == kResultTrue)
					updateKernelParameter (paramQueue->getParameterId (), value);
			}
		}
	}

	if (data.numSamples <= 0)
		return kResultTrue;

	// an inactive bus may carry null buffer addresses: there is nothing to process then
	if (!data.inputs || !data.outputs || data.numInputs < 1 || data.numOutputs < 1 ||
	    data.inputs[0].numChannels < 2 || data.outputs[0].numChannels < 2 ||
	    !data.inputs[0].channelBuffers32 || !data.outputs[0].channelBuffers32 ||
	    !data.inputs[0].channelBuffers32[0] || !data.inputs[0].channelBuffers32[1] ||
	    !data.outputs[0].channelBuffers32[0] || !data.outputs[0].channelBuffers32[1])
		return kResultTrue;

	Kernel::StereoBuffer inputs;
	Kernel::StereoBuffer outputs;

	auto& ins = data.inputs[0];
	inputs[0] = ins.channelBuffers32[0];
	inputs[1] = ins.channelBuffers32[1];
	auto& outs = data.outputs[0];
	outputs[0] = outs.channelBuffers32[0];
	outputs[1] = outs.channelBuffers32[1];

	if (doBypass)
	{
		for (auto index = 0; index < 2; ++index)
		{
			if (inputs[index] != outputs[index])
				memcpy(outputs[index], inputs[index], data.numSamples * sizeof (float));
		}
		outs.silenceFlags = ins.silenceFlags;
		return kResultTrue;
	}

	Kernel::TimeInfo timeInfo {};
	if (auto processContext = data.processContext)
	{
		if (processContext->state & Vst::ProcessContext::kTempoValid)
			timeInfo.tempo = processContext->tempo;
		if (processContext->state & Vst::ProcessContext::kTimeSigValid)
		{
			timeInfo.denominator = processContext->timeSigDenominator;
			timeInfo.numerator = processContext->timeSigNumerator;
		}
		if (processContext->state & Vst::ProcessContext::kProjectTimeMusicValid)
			timeInfo.ppqPos = processContext->projectTimeMusic;
		timeInfo.playing = processContext->state & Vst::ProcessContext::kPlaying;
	}

	auto peak = kernel.process (inputs, outputs, data.numSamples, timeInfo);

	// propagate possible silence to next plug-in; always write the flag, hosts may reuse the struct
	constexpr auto silence = 0.f;
	outs.silenceFlags = (peak.first <= silence && peak.second <= silence) ? 0x3 : 0;

	parameters[paramID(ParameterID::CutCount)] += kernel.getCutCount () / 1000.;
	parameters[paramID(ParameterID::BlockCount)] += kernel.getBlockCount () / 1000.;
	cutCountUpdater->process (parameters[paramID (ParameterID::CutCount)], data,
	                          [this] (auto, auto v, auto) {
		                          parameters[paramID (ParameterID::CutCount)] = 0.;
		                          return v;
	                          });
	blockCountUpdater->process (parameters[paramID (ParameterID::BlockCount)], data,
	                            [this] (auto, auto v, auto) {
		                            parameters[paramID (ParameterID::BlockCount)] = 0.;
		                            return v;
	                            });
	return kResultOk;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::setupProcessing (Vst::ProcessSetup& newSetup)
{
	kernel.setSampleRate (newSetup.sampleRate);
	// the engine's own defaults differ from the parameters, and the crusher frequencies depend on the rate
	for (auto index = 0u; index < parameters.size (); ++index)
		updateKernelParameter (index, parameters[index]);
	cutCountUpdater->init (newSetup.sampleRate, 30);
	blockCountUpdater->init (newSetup.sampleRate, 30);
	if (auto msg = owned (allocateMessage ()))
	{
		msg->setMessageID ("ProcessSetup");
		if (auto attr = msg->getAttributes ())
		{
			attr->setFloat ("SampleRate", newSetup.sampleRate);
			sendMessage (msg);
		}
	}
	return AudioEffect::setupProcessing (newSetup);
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::canProcessSampleSize (int32 symbolicSampleSize)
{
	if (symbolicSampleSize == Vst::kSample32)
		return kResultTrue;

	return kResultFalse;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::setState (IBStream* state)
{
	// called when we load a preset, the model has to be reloaded
	IBStreamer streamer (state, kLittleEndian);

	uint32 stateId = {};
	if (!streamer.readInt32u (stateId))
		return kResultFalse;
	if (stateId != StateIdentifier)
		return kResultFalse;
	uint32 numParametersInState = {};
	if (!streamer.readInt32u (numParametersInState))
		return kResultFalse;
	if (numParametersInState > paramID (ParameterID::ParameterCount))
		return kResultFalse;

	ParameterArray parameterState;
	for (auto index = 0u; index < parameterState.size (); ++index)
		parameterState[index] = parameterDescriptions[index].defaultNormalized;

	for (auto index = 0u; index < numParametersInState; ++index)
	{
		double value {};
		if (!streamer.readDouble (value))
			return kInternalError;
		if (value >= 0. && value <= 1.) // NaN or out of range would index past the tables
			parameterState[index] = value;
	}
	for (auto& [lo, hi] : MinMaxPairs) // a saved state can still hold min > max
	{
		if (parameterState[paramID (lo)] > parameterState[paramID (hi)])
			parameterState[paramID (hi)] = parameterState[paramID (lo)];
	}

	parameters = parameterState; // so getState is right before the next process call
	stateTransfer.transferObject_ui (std::make_unique<ParameterArray> (std::move (parameterState)));

	return kResultOk;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutProcessor::getState (IBStream* state)
{
	// here we need to save the model
	IBStreamer streamer (state, kLittleEndian);

	if (!streamer.writeInt32u (StateIdentifier))
		return kResultFalse;
	if (!streamer.writeInt32u (paramID (ParameterID::ParameterCount)))
		return kResultFalse;

	for (auto index = 0u; index < paramID (ParameterID::ParameterCount); ++index)
		streamer.writeDouble (parameters[index]);

	return kResultOk;
}

//------------------------------------------------------------------------
void LivecutProcessor::updateKernelParameter (ParamID pid, ParamValue value) noexcept
{
	// host values are untrusted: a bad id or NaN/out-of-range value must not index the tables below
	if (pid >= paramID (ParameterID::ParameterCount) || !(value >= 0. && value <= 1.))
		return;
	parameters[pid] = value;
	value = parameterDescriptions[pid].toNative (value);
	if (static_cast<ParameterID> (pid) == ParameterID::Bypass)
	{
		doBypass = value;
		return;
	}
	struct Setter
	{
		ParameterID id;
		void (*fn) (Kernel&, double);
	};
	static const Setter setters[] = {
	    {ParameterID::CutProc, [] (Kernel& k, double v) { k.setCutProc (v); }},
	    {ParameterID::SubDiv, [] (Kernel& k, double v) { k.setSubDiv (v); }},
	    {ParameterID::Seed, [] (Kernel& k, double v) { k.setSeed (v); }},
	    {ParameterID::Fade, [] (Kernel& k, double v) { k.setFade (v); }},
	    {ParameterID::MinAmp, [] (Kernel& k, double v) { k.setMinAmp (v); }},
	    {ParameterID::MaxAmp, [] (Kernel& k, double v) { k.setMaxAmp (v); }},
	    {ParameterID::MinPan, [] (Kernel& k, double v) { k.setMinPan (v); }},
	    {ParameterID::MaxPan, [] (Kernel& k, double v) { k.setMaxPan (v); }},
	    {ParameterID::MinPitch, [] (Kernel& k, double v) { k.setMinPitch (v); }},
	    {ParameterID::MaxPitch, [] (Kernel& k, double v) { k.setMaxPitch (v); }},
	    {ParameterID::Duty, [] (Kernel& k, double v) { k.setDuty (v); }},
	    {ParameterID::FillDuty, [] (Kernel& k, double v) { k.setFillDuty (v); }},
	    {ParameterID::MaxPhrase, [] (Kernel& k, double v) { k.setMaxPhrase (v); }},
	    {ParameterID::MinPhrase, [] (Kernel& k, double v) { k.setMinPhrase (v); }},
	    {ParameterID::CutProc11MaxRepeat, [] (Kernel& k, double v) { k.setMaxRepeat (v); }},
	    {ParameterID::CutProc11MinRepeat, [] (Kernel& k, double v) { k.setMinRepeat (v); }},
	    {ParameterID::CutProc11Stutter, [] (Kernel& k, double v) { k.setStutter (v); }},
	    {ParameterID::CutProc11Area, [] (Kernel& k, double v) { k.setArea (v); }},
	    {ParameterID::WarpCutStraight, [] (Kernel& k, double v) { k.setStraight (v); }},
	    {ParameterID::WarpCutRegular, [] (Kernel& k, double v) { k.setRegular (v); }},
	    {ParameterID::WarpCutRitard, [] (Kernel& k, double v) { k.setRitard (v); }},
	    {ParameterID::WarpCutSpeed, [] (Kernel& k, double v) { k.setSpeed (v); }},
	    {ParameterID::SQPusherActivity, [] (Kernel& k, double v) { k.setActivity (v); }},
	    {ParameterID::BeatAccentStrength, [] (Kernel& k, double v) { k.setAccentStrength (v); }},
	    {ParameterID::BeatAccentSyncopation, [] (Kernel& k, double v) { k.setSyncopation (v); }},
	    {ParameterID::BeatAccentDepth, [] (Kernel& k, double v) { k.setAccentDepth (v); }},
	    {ParameterID::EuclidHits, [] (Kernel& k, double v) { k.setEuclidHits (v); }},
	    {ParameterID::EuclidRotation, [] (Kernel& k, double v) { k.setEuclidRotation (v); }},
	    {ParameterID::FreezeHold, [] (Kernel& k, double v) { k.setFreezeHold (v); }},
	    {ParameterID::FreezeDecay, [] (Kernel& k, double v) { k.setFreezeDecay (v); }},
	    {ParameterID::FreezeShorten, [] (Kernel& k, double v) { k.setFreezeShorten (v); }},
	    {ParameterID::ScatterSpread, [] (Kernel& k, double v) { k.setScatterSpread (v); }},
	    {ParameterID::ScatterGrain, [] (Kernel& k, double v) { k.setScatterGrain (v); }},
	    {ParameterID::Reverse, [] (Kernel& k, double v) { k.setReverse (v); }},
	    {ParameterID::MotifLength, [] (Kernel& k, double v) { k.setMotifLength (v); }},
	    {ParameterID::MotifVariationAmount, [] (Kernel& k, double v) { k.setVariationAmount (v); }},
	    {ParameterID::MotifRepeatCount, [] (Kernel& k, double v) { k.setRepeatCount (v); }},
	    {ParameterID::CallPatternLength, [] (Kernel& k, double v) { k.setPatternLength (v); }},
	    {ParameterID::CallResponseChange, [] (Kernel& k, double v) { k.setResponseChange (v); }},
	    {ParameterID::CallAlternateEvery, [] (Kernel& k, double v) { k.setAlternateEvery (v); }},
	    {ParameterID::Crusher, [] (Kernel& k, double v) { k.setBitcrusher (v); }},
	    {ParameterID::CrusherMinBits, [] (Kernel& k, double v) { k.setMinBits (v); }},
	    {ParameterID::CrusherMaxBits, [] (Kernel& k, double v) { k.setMaxBits (v); }},
	    {ParameterID::CrusherMinFreq, [] (Kernel& k, double v) { k.setMinFreq (v); }},
	    {ParameterID::CrusherMaxFreq, [] (Kernel& k, double v) { k.setMaxFreq (v); }},
	    {ParameterID::Comb, [] (Kernel& k, double v) { k.setComb (v); }},
	    {ParameterID::CombType, [] (Kernel& k, double v) { k.setCombType (v); }},
	    {ParameterID::CombFeedback, [] (Kernel& k, double v) { k.setCombFeedback (v); }},
	    {ParameterID::CombMinDelay, [] (Kernel& k, double v) { k.setCombMinDelay (v); }},
	    {ParameterID::CombMaxDelay, [] (Kernel& k, double v) { k.setCombMaxDelay (v); }},
	};
	for (auto& setter : setters)
		if (setter.id == static_cast<ParameterID> (pid))
		{
			setter.fn (kernel, value);
			break;
		}
}

//------------------------------------------------------------------------
} // namespace Livecut
