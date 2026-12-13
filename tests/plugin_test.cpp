#include "controller.h"
#include "base/source/fstreamer.h"
#include "parameter.h"
#include "pids.h"
#include "processor.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace Steinberg;
using namespace Livecut;

#define CHECK(c, msg) if (!(c)) { std::printf ("%s\n", msg); return 1; }

int main ()
{
	// every list entry can be typed, including the last one
	for (auto id : {ParameterID::CutProc, ParameterID::SubDiv, ParameterID::CombType})
	{
		Parameter param (paramID (id), parameterDescriptions[paramID (id)]);
		CHECK (param.getNormalized () == param.getInfo ().defaultNormalizedValue, "not at default");
		for (int i = 0; i <= param.getInfo ().stepCount; ++i)
		{
			Vst::String128 text;
			Vst::ParamValue value = -1;
			param.toString (static_cast<double> (i) / param.getInfo ().stepCount, text);
			CHECK (param.fromString (text, value), "list entry not found");
		}
	}

	// a number followed by a unit still parses
	{
		Parameter fade (paramID (ParameterID::Fade), parameterDescriptions[paramID (ParameterID::Fade)]);
		Vst::ParamValue v = -1;
		const Vst::TChar text[] = {'5', '0', 'm', 's', 0};
		CHECK (fade.fromString (text, v) && v > 0.49 && v < 0.51, "unit text not parsed");
	}

	// saving right after loading, with no audio in between, returns what was loaded
	auto source = owned (new LivecutProcessor);
	MemoryStream saved, loaded;
	source->getState (&saved);
	const double value = 0.123;
	std::memcpy (saved.getData () + 8, &value, sizeof value); // first parameter, after id and count

	auto target = owned (new LivecutProcessor);
	saved.seek (0, IBStream::kIBSeekSet, nullptr);
	CHECK (target->setState (&saved) == kResultOk, "setState failed");
	target->getState (&loaded);
	CHECK (loaded.getSize () == saved.getSize () &&
	           std::memcmp (loaded.getData (), saved.getData (), saved.getSize ()) == 0,
	       "getState returned old values");

	// controller state loading: a truncated stream fails without changing anything,
	// a NaN value is ignored, and a saved min > max is clamped (processor does the same)
	{
		auto ctrl = owned (new LivecutController);
		CHECK (ctrl->initialize (nullptr) == kResultOk, "controller initialize failed");

		MemoryStream truncated;
		IBStreamer truncatedWriter (&truncated, kLittleEndian);
		truncatedWriter.writeInt32u (StateIdentifier);
		truncatedWriter.writeInt32u (paramID (ParameterID::ParameterCount));
		truncatedWriter.writeDouble (0.5);
		truncatedWriter.writeDouble (0.5);
		truncated.seek (0, IBStream::kIBSeekSet, nullptr);
		CHECK (ctrl->setComponentState (&truncated) != kResultOk, "truncated state accepted");
		CHECK (ctrl->getParamNormalized (paramID (ParameterID::CutProc)) == 0.,
		       "failed load changed a parameter");

		auto source = owned (new LivecutProcessor);
		MemoryStream saved;
		source->getState (&saved);
		const double nan = std::nan ("");
		const double lo = 0.9, hi = 0.1;
		std::memcpy (saved.getData () + 8, &nan, sizeof nan);
		std::memcpy (saved.getData () + 8 + paramID (ParameterID::MinPan) * sizeof (double), &lo,
			         sizeof lo);
		std::memcpy (saved.getData () + 8 + paramID (ParameterID::MaxPan) * sizeof (double), &hi,
			         sizeof hi);
		saved.seek (0, IBStream::kIBSeekSet, nullptr);
		CHECK (ctrl->setComponentState (&saved) == kResultOk, "crafted state rejected");
		CHECK (ctrl->getParamNormalized (paramID (ParameterID::CutProc)) == 0., "NaN value was applied");
		CHECK (ctrl->getParamNormalized (paramID (ParameterID::MaxPan)) == lo,
		       "min>max not clamped on load");

		ctrl->setParamNormalized (paramID (ParameterID::MaxAmp), 0.2);
		ctrl->setParamNormalized (paramID (ParameterID::MinAmp), 0.8);
		CHECK (ctrl->getParamNormalized (paramID (ParameterID::MaxAmp)) == 0.8,
		       "Amp pair not kept ordered");

		auto target = owned (new LivecutProcessor);
		MemoryStream inverted;
		source->getState (&inverted);
		std::memcpy (inverted.getData () + 8 + paramID (ParameterID::MinAmp) * sizeof (double), &lo,
			         sizeof lo);
		std::memcpy (inverted.getData () + 8 + paramID (ParameterID::MaxAmp) * sizeof (double), &hi,
			         sizeof hi);
		inverted.seek (0, IBStream::kIBSeekSet, nullptr);
		CHECK (target->setState (&inverted) == kResultOk, "processor setState failed");
		MemoryStream loaded;
		target->getState (&loaded);
		double maxAmp;
		std::memcpy (&maxAmp,
		             loaded.getData () + 8 + paramID (ParameterID::MaxAmp) * sizeof (double),
		             sizeof maxAmp);
		CHECK (maxAmp == lo, "processor did not clamp min>max");
	}

	// host automation with a bad parameter id or value must not crash or change anything
	{
		auto proc = owned (new LivecutProcessor);
		auto feed = [&] (Vst::ParamID pid, double value) {
			Vst::ParameterChanges changes;
			int32 index;
			changes.addParameterData (pid, index)->addPoint (0, value, index);
			Vst::ProcessData data;
			data.inputParameterChanges = &changes;
			proc->process (data); // numSamples 0: parameter handling only, no audio buffers needed
		};
		feed (9999, 0.5);
		feed (paramID (ParameterID::SubDiv), -0.5);
		feed (paramID (ParameterID::SubDiv), std::nan (""));
		feed (paramID (ParameterID::SubDiv), 1.5);

		MemoryStream state;
		proc->getState (&state);
		double subDiv;
		std::memcpy (&subDiv,
		             state.getData () + 8 + paramID (ParameterID::SubDiv) * sizeof (double),
		             sizeof subDiv);
		CHECK (subDiv == parameterDescriptions[paramID (ParameterID::SubDiv)].defaultNormalized,
		       "bad host value changed a parameter");

		feed (paramID (ParameterID::Fade), 0.5); // a valid value still applies
		MemoryStream after;
		proc->getState (&after);
		double fade;
		std::memcpy (&fade, after.getData () + 8 + paramID (ParameterID::Fade) * sizeof (double),
		             sizeof fade);
		CHECK (fade == 0.5, "valid host value was ignored");
	}

	// silenceFlags: set for a silent block, and cleared again for a loud one
	// even when the host reuses the output struct without zeroing it
	{
		auto proc = owned (new LivecutProcessor);
		Vst::ProcessSetup setup {};
		setup.sampleRate = 44100;
		setup.maxSamplesPerBlock = 512;
		setup.symbolicSampleSize = Vst::kSample32;
		proc->setupProcessing (setup);

		float in[512], left[512], right[512];
		float* inChannels[] = {in, in};
		float* outChannels[] = {left, right};
		Vst::AudioBusBuffers inBus {}, outBus {};
		inBus.numChannels = outBus.numChannels = 2;
		inBus.channelBuffers32 = inChannels;
		outBus.channelBuffers32 = outChannels;

		Vst::ProcessContext ctx {};
		ctx.state = Vst::ProcessContext::kTempoValid | Vst::ProcessContext::kTimeSigValid |
		            Vst::ProcessContext::kProjectTimeMusicValid | Vst::ProcessContext::kPlaying;
		ctx.tempo = 120;
		ctx.timeSigNumerator = 4;
		ctx.timeSigDenominator = 4;

		auto runBlock = [&] (float level, double ppq) {
			std::fill_n (in, 512, level);
			outBus.silenceFlags = 0x3; // dirty struct, as a reusing host would leave it
			ctx.projectTimeMusic = ppq;
			Vst::ProcessData data;
			data.numSamples = 512;
			data.numInputs = data.numOutputs = 1;
			data.inputs = &inBus;
			data.outputs = &outBus;
			data.processContext = &ctx;
			proc->process (data);
			return outBus.silenceFlags;
		};
		CHECK (runBlock (0.f, 0.) == 0x3, "silent block did not set silenceFlags");

		bool sawLoud = false;
		for (int b = 0; b < 2000 && !sawLoud; ++b)
			sawLoud = runBlock (0.5f, b * 512 / 44100. * 2) == 0;
		CHECK (sawLoud, "loud block did not clear silenceFlags");
	}
	return 0;
}
