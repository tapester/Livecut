#include "controller.h"
#include "base/source/fstreamer.h"
#include "parameter.h"
#include "pids.h"
#include "processor.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/vst/vstpresetkeys.h"
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace Steinberg;
using namespace Livecut;

void* moduleHandle = nullptr; // normally defined by the SDK's macmain.cpp in the plug-in target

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

		// the controller's custom conversions: crusher freq follows the sample rate
		// (updated by the ProcessSetup message), unit parameters print their unit
		{
			auto textOf = [] (Parameter* param, double norm) {
				Vst::String128 text {};
				param->toString (norm, text);
				std::string out;
				for (auto c : text)
				{
					if (c == 0)
						break;
					out += c < 128 ? static_cast<char> (c) : '?';
				}
				return out;
			};
			auto* freq = static_cast<Parameter*> (
			    ctrl->getParameterObject (paramID (ParameterID::CrusherMinFreq)));
			CHECK (freq != nullptr && std::fabs (freq->toPlain (0.5) - 22270.5) < 0.01,
			       "crusher freq plain conversion wrong at 44.1k");
			CHECK (std::fabs (freq->toNormalized (22270.5) - 0.5) < 0.001,
			       "crusher freq normalized conversion wrong at 44.1k");

			Vst::HostMessage msg;
			msg.setMessageID ("ProcessSetup");
			msg.getAttributes ()->setFloat ("SampleRate", 48000.);
			CHECK (ctrl->notify (&msg) == kResultTrue, "sample-rate notify rejected");
			CHECK (std::fabs (freq->toPlain (0.5) - 24240.) < 0.01,
			       "crusher freq did not follow the new sample rate");
			CHECK (textOf (freq, 0.5) == "24240Hz", "crusher freq text wrong");

			auto* fade = static_cast<Parameter*> (ctrl->getParameterObject (paramID (ParameterID::Fade)));
			CHECK (fade != nullptr && textOf (fade, 0.5) == "50ms", "fade unit text wrong");
			auto* minPhrase = static_cast<Parameter*> (
			    ctrl->getParameterObject (paramID (ParameterID::MinPhrase)));
			CHECK (minPhrase != nullptr && textOf (minPhrase, 0.375) == "4 bar",
			        "phrase unit text wrong");

			// fires the editor delegate's CutProc listener (views are null here)
			ctrl->setParamNormalized (paramID (ParameterID::CutProc), 0.5);
		}

		// zoom from the project state: sane values round-trip, insane ones are ignored
		{
			struct ProjectStream : IBStream, Vst::IStreamAttributes
			{
				MemoryStream memory;
				IPtr<Vst::IAttributeList> attributes {Vst::HostAttributeList::make ()};
				ProjectStream () { attributes->setString (Vst::PresetAttributes::kStateType, u"Project"); }
				tresult PLUGIN_API queryInterface (const TUID _iid, void** obj) override
				{
					QUERY_INTERFACE (_iid, obj, IBStream::iid, IBStream)
					QUERY_INTERFACE (_iid, obj, Vst::IStreamAttributes::iid, Vst::IStreamAttributes)
					*obj = nullptr;
					return kNoInterface;
				}
				uint32 PLUGIN_API addRef () override { return 1; }
				uint32 PLUGIN_API release () override { return 1; }
				tresult PLUGIN_API read (void* buffer, int32 numBytes, int32* numBytesRead = nullptr) override
				{
					return memory.read (buffer, numBytes, numBytesRead);
				}
				tresult PLUGIN_API write (void* buffer, int32 numBytes, int32* numBytesWritten = nullptr) override
				{
					return memory.write (buffer, numBytes, numBytesWritten);
				}
				tresult PLUGIN_API seek (int64 pos, int32 mode, int64* result = nullptr) override
				{
					return memory.seek (pos, mode, result);
				}
				tresult PLUGIN_API tell (int64* pos) override { return memory.tell (pos); }
				tresult PLUGIN_API getFileName (Vst::String128) override { return kResultFalse; }
				Vst::IAttributeList* PLUGIN_API getAttributes () override { return attributes; }
			};
			auto zoomAfter = [&] (double v) {
				ProjectStream in;
				IBStreamer writer (&in, kLittleEndian);
				writer.writeDouble (v);
				in.seek (0, IBStream::kIBSeekSet, nullptr);
				ctrl->setState (&in);
				ProjectStream out;
				ctrl->getState (&out);
				out.seek (0, IBStream::kIBSeekSet, nullptr);
				IBStreamer reader (&out, kLittleEndian);
				double got {};
				return reader.readDouble (got) ? got : -1.;
			};
			CHECK (zoomAfter (1.75) == 1.75, "valid zoom not applied/saved");
			CHECK (zoomAfter (0.) == 1.75, "zero zoom applied");
			CHECK (zoomAfter (std::nan ("")) == 1.75, "NaN zoom applied");
			CHECK (zoomAfter (1e300) == 1.75, "huge zoom applied");
			CHECK (zoomAfter (-2.) == 1.75, "negative zoom applied");
		}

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

	// incomplete host data must not crash process(): an empty automation queue
	// (a strict queue records any out-of-range index) and null bus buffers
	{
		struct StrictQueue : Vst::IParamValueQueue
		{
			bool badIndex {false};
			tresult PLUGIN_API queryInterface (const TUID, void**) override { return kNoInterface; }
			uint32 PLUGIN_API addRef () override { return 1; }
			uint32 PLUGIN_API release () override { return 1; }
			Vst::ParamID PLUGIN_API getParameterId () override { return paramID (ParameterID::Fade); }
			int32 PLUGIN_API getPointCount () override { return 0; }
			tresult PLUGIN_API getPoint (int32 index, int32&, Vst::ParamValue&) override
			{
				badIndex = badIndex || index < 0;
				return kResultFalse;
			}
			tresult PLUGIN_API addPoint (int32, Vst::ParamValue, int32& index) override
			{
				index = 0;
				return kResultFalse;
			}
		};
		struct StrictChanges : Vst::IParameterChanges
		{
			StrictQueue* queue {nullptr};
			tresult PLUGIN_API queryInterface (const TUID, void**) override { return kNoInterface; }
			uint32 PLUGIN_API addRef () override { return 1; }
			uint32 PLUGIN_API release () override { return 1; }
			int32 PLUGIN_API getParameterCount () override { return 1; }
			Vst::IParamValueQueue* PLUGIN_API getParameterData (int32) override { return queue; }
			Vst::IParamValueQueue* PLUGIN_API addParameterData (const Vst::ParamID&, int32& index) override
			{
				index = 0;
				return queue;
			}
		};

		auto proc = owned (new LivecutProcessor);
		StrictQueue queue;
		StrictChanges changes;
		changes.queue = &queue;
		Vst::ProcessData data;
		data.inputParameterChanges = &changes;
		CHECK (proc->process (data) == kResultOk, "empty automation queue failed");
		CHECK (!queue.badIndex, "getPoint called with a negative index");

		float left[512] = {};
		float* nullChannels[] = {nullptr, nullptr};
		float* outChannels[] = {left, left};
		Vst::AudioBusBuffers inBus {}, outBus {};
		inBus.numChannels = outBus.numChannels = 2;
		inBus.channelBuffers32 = nullChannels; // inactive bus: null buffer addresses are legal
		outBus.channelBuffers32 = outChannels;
		Vst::ProcessData inactive;
		inactive.numSamples = 512;
		inactive.numInputs = inactive.numOutputs = 1;
		inactive.inputs = &inBus;
		inactive.outputs = &outBus;
		CHECK (proc->process (inactive) == kResultOk, "inactive bus failed");
		CHECK (left[0] == 0.f, "inactive bus touched the output");
	}

	// a state loaded with setState reaches the kernel on the next process() call:
	// Bypass is observable, because bypass copies the input verbatim and the
	// fresh kernel would output silence instead
	{
		auto proc = owned (new LivecutProcessor);
		Vst::ProcessSetup setup {};
		setup.sampleRate = 44100;
		setup.maxSamplesPerBlock = 512;
		setup.symbolicSampleSize = Vst::kSample32;
		proc->setupProcessing (setup);

		auto source = owned (new LivecutProcessor);
		MemoryStream saved;
		source->getState (&saved);
		const double bypass = 1.;
		std::memcpy (saved.getData () + 8 + paramID (ParameterID::Bypass) * sizeof (double), &bypass,
		             sizeof bypass);
		saved.seek (0, IBStream::kIBSeekSet, nullptr);
		CHECK (proc->setState (&saved) == kResultOk, "setState failed");

		float in[512], left[512] = {}, right[512] = {};
		for (int i = 0; i < 512; ++i)
			in[i] = i * 0.001f;
		float* inChannels[] = {in, in};
		float* outChannels[] = {left, right};
		Vst::AudioBusBuffers inBus {}, outBus {};
		inBus.numChannels = outBus.numChannels = 2;
		inBus.channelBuffers32 = inChannels;
		outBus.channelBuffers32 = outChannels;
		Vst::ProcessData data;
		data.numSamples = 512;
		data.numInputs = data.numOutputs = 1;
		data.inputs = &inBus;
		data.outputs = &outBus;
		CHECK (proc->process (data) == kResultOk, "process after setState failed");
		CHECK (std::equal (in, in + 512, left) && std::equal (in, in + 512, right),
		       "state bypass never reached the kernel");
	}

	// bypass driven by automation: input copied verbatim, input silence flags propagated
	{
		auto proc = owned (new LivecutProcessor);
		Vst::ProcessSetup setup {};
		setup.sampleRate = 44100;
		setup.maxSamplesPerBlock = 512;
		setup.symbolicSampleSize = Vst::kSample32;
		proc->setupProcessing (setup);

		Vst::ParameterChanges changes;
		int32 index;
		changes.addParameterData (paramID (ParameterID::Bypass), index)->addPoint (0, 1., index);
		Vst::ProcessData queueData;
		queueData.inputParameterChanges = &changes;
		proc->process (queueData);

		float in[512], left[512] = {}, right[512] = {};
		for (int i = 0; i < 512; ++i)
			in[i] = i * 0.001f - 0.25f;
		float* inChannels[] = {in, in};
		float* outChannels[] = {left, right};
		Vst::AudioBusBuffers inBus {}, outBus {};
		inBus.numChannels = outBus.numChannels = 2;
		inBus.channelBuffers32 = inChannels;
		outBus.channelBuffers32 = outChannels;
		outBus.silenceFlags = 0x3; // dirty: bypass must overwrite with the input flags (0)
		Vst::ProcessData data;
		data.numSamples = 512;
		data.numInputs = data.numOutputs = 1;
		data.inputs = &inBus;
		data.outputs = &outBus;
		CHECK (proc->process (data) == kResultOk, "bypass process failed");
		CHECK (std::equal (in, in + 512, left) && std::equal (in, in + 512, right),
		       "bypass did not copy the input");
		CHECK (outBus.silenceFlags == 0, "bypass did not propagate the input silence flags");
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

	// cut/block meters: with no output queue the counts keep accumulating
	// instead of being reset unsent; once a queue exists they send and reset
	{
		auto proc = owned (new LivecutProcessor);
		Vst::ProcessSetup setup {};
		setup.sampleRate = 44100;
		setup.maxSamplesPerBlock = 512;
		setup.symbolicSampleSize = Vst::kSample32;
		proc->setupProcessing (setup);

		auto feed = [&] (Vst::ParamID pid, double value) {
			Vst::ParameterChanges changes;
			int32 index;
			changes.addParameterData (pid, index)->addPoint (0, value, index);
			Vst::ProcessData data;
			data.inputParameterChanges = &changes;
			proc->process (data);
		};
		feed (paramID (ParameterID::SubDiv), 1.); // 64 steps/bar: many, short cuts
		feed (paramID (ParameterID::CutProc11Stutter), 1.);
		feed (paramID (ParameterID::CutProc11Area), 1.);

		float in[512], left[512], right[512];
		std::fill_n (in, 512, 0.5f);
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

		Vst::ParameterChanges output;
		auto runBlocks = [&] (int from, int count, bool withOutput) {
			for (int b = from; b < from + count; ++b)
			{
				ctx.projectTimeMusic = b * 512 / 44100. * 2;
				Vst::ProcessData data;
				data.numSamples = 512;
				data.numInputs = data.numOutputs = 1;
				data.inputs = &inBus;
				data.outputs = &outBus;
				data.processContext = &ctx;
				if (withOutput)
					data.outputParameterChanges = &output;
				proc->process (data);
				if (withOutput && output.getParameterCount () > 0)
					break;
			}
		};
		auto cutCount = [&] {
			MemoryStream state;
			proc->getState (&state);
			double value;
			std::memcpy (&value,
			             state.getData () + 8 + paramID (ParameterID::CutCount) * sizeof (double),
			             sizeof value);
			return value;
		};

		runBlocks (0, 3000, false);
		CHECK (cutCount () > 0.05, "cut counter was reset without being sent");

		runBlocks (3000, 100, true);
		CHECK (output.getParameterCount () > 0, "cut counter never sent to the host");
		CHECK (cutCount () < 0.05, "cut counter not reset after sending");
	}
	return 0;
}
