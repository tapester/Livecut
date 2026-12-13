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
#include "controller.h"
#include "paramdesc.h"
#include "parameter.h"
#include "pids.h"
#include "editordelegate.h"
#include "public.sdk/source/vst/vsthelpers.h"
#include "base/source/fstreamer.h"

#include <string>
#include <string_view>

using namespace Steinberg;

//------------------------------------------------------------------------
namespace Livecut {

//------------------------------------------------------------------------
// LivecutController Implementation
//------------------------------------------------------------------------
LivecutController::LivecutController () = default;
LivecutController::~LivecutController () = default;

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::initialize (FUnknown* context)
{
	// Here the Plug-in will be instanciated

	//---do not forget to call parent ------
	tresult result = EditControllerEx1::initialize (context);
	if (result != kResultOk)
	{
		return result;
	}

	for (auto pid = 0; pid < paramID (ParameterID::ParameterCount); ++pid)
	{
		auto param = new Parameter (pid, parameterDescriptions[pid]);
		param->setPrecision (0);
		parameters.addParameter (param);
	}

	parameters.getParameter (paramID (ParameterID::Bypass))->getInfo ().flags |=
	    Vst::ParameterInfo::kIsBypass;

	parameters.getParameter (paramID (ParameterID::CutCount))->getInfo ().flags =
	    Vst::ParameterInfo::kIsReadOnly;
	parameters.getParameter (paramID (ParameterID::BlockCount))->getInfo ().flags =
	    Vst::ParameterInfo::kIsReadOnly;

	editorDelegate = std::make_unique<EditorDelegate> (parameters);

	auto freqToPlainFunc = [sampleRate = &sampleRate] (const Parameter& param, Vst::ParamValue norm)
	{
		return normalizedToPlain (*sampleRate / 100, *sampleRate, norm);
	};
	auto freqToNormFunc = [sampleRate = &sampleRate] (const Parameter& param, Vst::ParamValue norm)
	{
		return plainToNormalized (*sampleRate / 100, *sampleRate, norm);
	};

	if (auto param = static_cast<Parameter*> (
	        parameters.getParameter (paramID (ParameterID::CrusherMinFreq))))
	{
		param->setCustomToPlainFunc (freqToPlainFunc);
		param->setCustomToNormalizedFunc (freqToNormFunc);
	}
	if (auto param = static_cast<Parameter*> (
	        parameters.getParameter (paramID (ParameterID::CrusherMaxFreq))))
	{
		param->setCustomToPlainFunc (freqToPlainFunc);
		param->setCustomToNormalizedFunc (freqToNormFunc);
	}

	// show units like the original GUI; typed input still parses (scanFloat stops at the unit)
	const std::pair<ParameterID, const char16_t*> units[] = {
	    {ParameterID::Fade, u"ms"}, {ParameterID::MinPhrase, u" bar"},
	    {ParameterID::MaxPhrase, u" bar"}, {ParameterID::CutProc11MinRepeat, u" rep"},
	    {ParameterID::CutProc11MaxRepeat, u" rep"}, {ParameterID::CrusherMinBits, u"bit"},
	    {ParameterID::CrusherMaxBits, u"bit"}, {ParameterID::CrusherMinFreq, u"Hz"},
	    {ParameterID::CrusherMaxFreq, u"Hz"}, {ParameterID::MinPitch, u"cen"},
	    {ParameterID::MaxPitch, u"cen"}};
	for (auto& [pid, unit] : units)
	{
		if (auto param = static_cast<Parameter*> (parameters.getParameter (paramID (pid))))
		{
			param->setCustomToStringFunc (
			    [unit] (const Parameter& p, Vst::ParamValue norm, Vst::String128 out)
			    {
				    UString w (out, str16BufferSize (Vst::String128));
				    if (!w.printFloat (p.toPlain (norm), 0))
					    out[0] = 0;
				    else
					    tstrcat (out, reinterpret_cast<const Vst::TChar*> (unit));
			    });
		}
	}

	return result;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::terminate ()
{
	// Here the Plug-in will be de-instanciated, last possibility to remove some memory!
	editorDelegate.reset ();

	//---do not forget to call parent ------
	return EditControllerEx1::terminate ();
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::setComponentState (IBStream* state)
{
	// Here you get the state of the component (Processor part)
	if (!state)
		return kResultFalse;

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

	std::array<double, paramID (ParameterID::ParameterCount)> values;
	for (auto index = 0u; index < values.size (); ++index)
		values[index] = parameterDescriptions[index].defaultNormalized;
	for (auto index = 0u; index < numParametersInState; ++index)
	{
		double value {};
		if (!streamer.readDouble (value))
			return kResultFalse; // truncated stream: fail instead of silently zeroing the rest
		if (value >= 0. && value <= 1.) // NaN would poison the parameter conversions
			values[index] = value;
	}
	for (auto index = 0u; index < values.size (); ++index)
	{
		if (auto parameter = parameters.getParameterByIndex (index))
			parameter->setNormalized (values[index]);
	}
	for (auto& [lo, hi] : MinMaxPairs) // a saved state can still hold min > max
	{
		if (auto *loParam = parameters.getParameterByIndex (paramID (lo)),
		     *hiParam = parameters.getParameterByIndex (paramID (hi));
		    loParam && hiParam && loParam->getNormalized () > hiParam->getNormalized ())
			hiParam->setNormalized (loParam->getNormalized ());
	}

	return kResultOk;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::setState (IBStream* state)
{
	// Here you get the state of the controller

	if (Vst::Helpers::isProjectState (state) == kResultTrue)
	{
		IBStreamer streamer (state, kLittleEndian);
		double value {};
		// a corrupt project state must not open the editor at an insane zoom (NaN fails both comparisons)
		if (streamer.readDouble (value) && value >= 0.5 && value <= 4.)
			editorDelegate->editorZoom = value;
	}

	return kResultTrue;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::setParamNormalized (Vst::ParamID id, Vst::ParamValue value)
{
	auto result = EditControllerEx1::setParamNormalized (id, value);
	// {min, max}: the one that was just changed pushes the other along
	for (auto& p : MinMaxPairs)
	{
		auto isMin = id == paramID (p.first);
		if (!isMin && id != paramID (p.second))
			continue;
		auto other = paramID (isMin ? p.second : p.first);
		auto otherValue = getParamNormalized (other);
		if (isMin ? otherValue >= value : otherValue <= value)
			break;
		EditControllerEx1::setParamNormalized (other, value);
		beginEdit (other);
		performEdit (other, value);
		endEdit (other);
		break;
	}
	return result;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::getState (IBStream* state)
{
	// Here you are asked to deliver the state of the controller (if needed)
	// Note: the real state of your plug-in is saved in the processor

	if (Vst::Helpers::isProjectState (state) == kResultTrue) // kResultTrue is 0: a plain if() would invert this
	{
		IBStreamer streamer (state, kLittleEndian);
		streamer.writeDouble (editorDelegate->editorZoom);
	}

	return kResultTrue;
}

//------------------------------------------------------------------------
IPlugView* PLUGIN_API LivecutController::createView (FIDString name)
{
	// Here the Host wants to open your editor (if you have one)
	if (FIDStringsEqual (name, Vst::ViewType::kEditor))
	{
#if defined(LIVECUT_VSTGUI_SUPPORT) && VSTGUI_NEWER_THAN_4_10
		auto editor = new VSTGUI::VST3Editor (this, "editor", "editor.uidesc");
		editor->setDelegate (editorDelegate.get ());
		return editor;
#else
		return nullptr;
#endif
	}
	return nullptr;
}

//------------------------------------------------------------------------
void LivecutController::onSampleRateChange (double sr)
{
	sampleRate = sr;
}

//------------------------------------------------------------------------
tresult PLUGIN_API LivecutController::notify (Vst::IMessage* message)
{
	auto msgID = message->getMessageID ();
	if (!msgID)
		return kResultFalse;
	if (std::string_view (msgID) == "ProcessSetup")
	{
		if (auto attrs = message->getAttributes ())
		{
			double sr;
			if (attrs->getFloat ("SampleRate", sr) == kResultTrue)
			{
				onSampleRateChange (sr);
			}
		}
		return kResultTrue;
	}
	return kResultFalse;
}

//------------------------------------------------------------------------
} // namespace Livecut
