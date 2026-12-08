#include "parameter.h"
#include "pids.h"
#include "processor.h"
#include "pluginterfaces/base/ustring.h"
#include "public.sdk/source/common/memorystream.h"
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
	return 0;
}
