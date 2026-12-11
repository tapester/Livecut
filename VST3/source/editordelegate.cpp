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

#include "editordelegate.h"
#include <algorithm>
#include "parameter.h"
#include "pids.h"

#ifdef LIVECUT_VSTGUI_SUPPORT
#include "vstgui4/vstgui/lib/animation/animations.h"
#include "vstgui4/vstgui/lib/animation/timingfunctions.h"
#include "vstgui4/vstgui/lib/cframe.h"
#include "vstgui4/vstgui/lib/controls/ccontrol.h"
#include "vstgui4/vstgui/lib/controls/cslider.h"
#include "vstgui4/vstgui/lib/iviewlistener.h"
#include "vstgui4/vstgui/uidescription/uiattributes.h"
#endif

//------------------------------------------------------------------------
namespace Livecut {

#if defined(LIVECUT_VSTGUI_SUPPORT) && VSTGUI_NEWER_THAN_4_10
const std::vector<double> LivecutController::EditorDelegate::zoomFactors = {0.75, 1.0,  1.25,
                                                                            1.50, 1.75, 2.0};
using namespace VSTGUI;
//------------------------------------------------------------------------
// a round knob; the - and + buttons next to a list or stepped value draw their sign on it
static void drawKnob (CDrawContext* context, CRect r)
{
	r.inset (1., 1.);
	context->setDrawMode (kAntiAliasing);
	context->setFillColor ({0xee, 0xee, 0xee});
	context->setFrameColor ({0x55, 0x55, 0x55});
	context->setLineWidth (1.);
	context->drawEllipse (r, kDrawFilledAndStroked);
}

//------------------------------------------------------------------------
class StepButton : public CControl
{
public:
	StepButton (int direction, const Steinberg::Vst::ParameterContainer& params)
	: CControl ({0, 0, 20, 20}), direction (direction), params (params)
	{
	}

	void draw (CDrawContext* context) override
	{
		auto r = getViewSize ();
		drawKnob (context, r);
		auto c = r.getCenter ();
		context->setFrameColor ({0x11, 0x11, 0x11});
		context->setLineWidth (1.6);
		context->drawLine ({c.x - 4, c.y}, {c.x + 4, c.y});
		if (direction > 0)
			context->drawLine ({c.x, c.y - 4}, {c.x, c.y + 4});
		setDirty (false);
	}

	void onMouseDownEvent (MouseDownEvent& event) override
	{
		if (!event.buttonState.isLeft ())
			return;
		beginEdit ();
		step (direction); // fast clicks must keep stepping, so no double-click reset here
		valueChanged ();
		endEdit ();
		event.consumed = true;
	}

	void onMouseWheelEvent (MouseWheelEvent& event) override
	{
		if (event.deltaY == 0.)
			return;
		beginEdit ();
		step (event.deltaY > 0. ? 1 : -1);
		valueChanged ();
		endEdit ();
		event.consumed = true;
	}

	CLASS_METHODS_NOCOPY (StepButton, CControl);

private:
	void step (int dir)
	{
		auto param = params.getParameter (static_cast<Steinberg::Vst::ParamID> (getTag ()));
		if (!param || param->getInfo ().stepCount == 0)
			return;
		auto stepSize = 1.f / param->getInfo ().stepCount;
		// the editor gives stepped controls the range 0..stepCount
		setValueNormalized (std::clamp (static_cast<float> (param->getNormalized ()) + dir * stepSize, 0.f, 1.f));
	}

	int direction;
	const Steinberg::Vst::ParameterContainer& params;
};

//------------------------------------------------------------------------
// the help picture, drawn over the whole editor. Wheel or drag to scroll, click the cross to close.
class HelpPopup : public CView
{
public:
	HelpPopup (const CRect& size, CBitmap* bitmap, CFontRef font, bool fit)
	: CView (size), bitmap (bitmap), font (font), fit (fit)
	{
	}

	void draw (CDrawContext* context) override
	{
		auto r = getViewSize ();
		context->setFillColor ({0, 0, 0, 225});
		context->drawRect (r, kDrawFilled);
		auto scale = scaleFor (r);
		auto dx = fit ? (r.getWidth () - bitmap->getWidth () * scale) / 2 : 0.;
		auto dy = fit ? (r.getHeight () - bitmap->getHeight () * scale) / 2 : 0.;
		{
			CDrawContext::Transform t (*context, CGraphicsTransform ().scale (scale, scale).translate (r.left + dx, r.top + dy - offset));
			bitmap->draw (context, CRect (0, 0, bitmap->getWidth (), bitmap->getHeight ()));
		}
		auto c = closeRect ();
		context->setFillColor ({0xf2, 0x9a, 0x12});
		context->drawRect (c, kDrawFilled);
		context->setFont (font);
		context->setFontColor (kBlackCColor);
		context->drawString ("\u00d7", c, kCenterText);
		setDirty (false);
	}

	void onMouseDownEvent (MouseDownEvent& event) override
	{
		if (closeRect ().pointInside (event.mousePosition))
		{
			if (auto frame = getFrame ())
				frame->doAfterEventProcessing ([frame, this] () { frame->removeView (this); });
		}
		else
		{
			dragging = true;
			moved = false;
			lastY = event.mousePosition.y;
		}
		event.consumed = true;
	}

	void onMouseMoveEvent (MouseMoveEvent& event) override
	{
		if (dragging)
		{
			moved = moved || std::abs (lastY - event.mousePosition.y) > 3;
			scroll (lastY - event.mousePosition.y);
			lastY = event.mousePosition.y;
		}
		event.consumed = true;
	}

	void onMouseUpEvent (MouseUpEvent& event) override
	{
		// a plain click (no scrolling) also closes, so there is always a way back
		if (dragging && !moved)
			if (auto frame = getFrame ())
				frame->doAfterEventProcessing ([frame, this] () { frame->removeView (this); });
		dragging = false;
		event.consumed = true;
	}

	void onMouseWheelEvent (MouseWheelEvent& event) override
	{
		scroll (-event.deltaY * 60.);
		event.consumed = true;
	}

private:
	CRect closeRect () const
	{
		auto r = getViewSize ();
		return {r.right - 34, r.top + 8, r.right - 8, r.top + 34};
	}

	// the overview is scaled to the window width and scrolls; a single algorithm diagram is shown whole
	double scaleFor (const CRect& r) const
	{
		auto w = r.getWidth () / bitmap->getWidth ();
		return fit ? std::min (w, r.getHeight () / bitmap->getHeight ()) : w;
	}

	void scroll (double dy)
	{
		auto r = getViewSize ();
		auto maxOffset = std::max (0., bitmap->getHeight () * scaleFor (r) - r.getHeight ());
		offset = std::clamp (offset + dy, 0., maxOffset);
		invalid ();
	}

	SharedPointer<CBitmap> bitmap;
	SharedPointer<CFontDesc> font;
	bool fit;
	double offset {0.};
	double lastY {0.};
	bool dragging {false};
	bool moved {false};
};

//------------------------------------------------------------------------
// opens a picture popup: the HELP text button, or a round "i" next to an algorithm heading
class HelpButton : public CView
{
public:
	HelpButton (CBitmap* bitmap, CFontRef font, bool icon)
	: CView (icon ? CRect (0, 0, 20, 20) : CRect (0, 0, 44, 20)), bitmap (bitmap), font (font), icon (icon)
	{
	}

	void draw (CDrawContext* context) override
	{
		auto r = getViewSize ();
		context->setFont (font);
		if (icon)
		{
			r.inset (1.5, 1.5);
			context->setFillColor (hover ? CColor (0xf2, 0x9a, 0x12) : CColor (0x2a, 0x2a, 0x2a));
			context->setFrameColor ({0xf2, 0x9a, 0x12});
			context->setLineWidth (1.5);
			context->drawEllipse (r, kDrawFilledAndStroked);
			context->setFontColor (hover ? kBlackCColor : CColor (0xf2, 0x9a, 0x12));
			context->drawString ("i", r, kCenterText);
		}
		else
		{
			context->setFontColor ({0x11, 0x11, 0x11});
			context->drawString ("HELP", r, kCenterText);
		}
		setDirty (false);
	}

	void onMouseEnterEvent (MouseEnterEvent& event) override
	{
		hover = true;
		invalid ();
		event.consumed = true;
	}

	void onMouseExitEvent (MouseExitEvent& event) override
	{
		hover = false;
		invalid ();
		event.consumed = true;
	}

	void onMouseDownEvent (MouseDownEvent& event) override
	{
		if (auto frame = getFrame (); frame && bitmap && event.buttonState.isLeft ())
		{
			// the frame size is already zoomed, but child views use unzoomed coordinates
			auto t = frame->getTransform ();
			CRect r (0, 0, frame->getWidth () / t.m11, frame->getHeight () / t.m22);
			frame->addView (new HelpPopup (r, bitmap, font, icon));
		}
		event.consumed = true;
	}

private:
	SharedPointer<CBitmap> bitmap;
	SharedPointer<CFontDesc> font;
	bool icon;
	bool hover {false};
};

//------------------------------------------------------------------------
// an on/off switch
class SwitchView : public CControl
{
public:
	SwitchView (CFontRef font) : CControl ({0, 0, 52, 20}), font (font) {}

	void draw (CDrawContext* context) override
	{
		auto on = getValueNormalized () > 0.5f;
		auto r = getViewSize ();
		context->setDrawMode (kAntiAliasing);
		context->setFillColor (on ? CColor (0xf2, 0x9a, 0x12) : CColor (0x99, 0x99, 0x99));
		if (auto path = owned (context->createRoundRectGraphicsPath (r, r.getHeight () / 2.)))
			context->drawGraphicsPath (path, CDrawContext::kPathFilled);
		CRect knob (r.left, r.top, r.left + r.getHeight (), r.bottom);
		if (on)
			knob.offset (r.getWidth () - r.getHeight (), 0);
		drawKnob (context, knob);
		CRect text (r);
		if (on)
			text.right -= r.getHeight () - 2;
		else
			text.left += r.getHeight () - 2;
		context->setFont (font);
		context->setFontColor (kWhiteCColor);
		context->drawString (on ? "ON" : "OFF", text, kCenterText);
		setDirty (false);
	}

	void onMouseDownEvent (MouseDownEvent& event) override
	{
		if (!event.buttonState.isLeft ())
			return;
		beginEdit ();
		setValueNormalized (getValueNormalized () > 0.5f ? 0.f : 1.f);
		valueChanged ();
		endEdit ();
		event.consumed = true;
	}

	CLASS_METHODS_NOCOPY (SwitchView, CControl);

private:
	SharedPointer<CFontDesc> font;
};

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::init ()
{
	if (auto param = getParameterByIndex (paramID (ParameterID::CutProc)))
	{
		param->addListener (
		    [this] (const auto& param, auto value) { onCutProcChanged (param, value); });
	}
	std::fill (cutProcContainers.begin (), cutProcContainers.end (), nullptr);
}

//------------------------------------------------------------------------
Parameter* LivecutController::EditorDelegate::getParameterByIndex (uint32_t index) const
{
	return static_cast<Parameter*> (parameters.getParameterByIndex (index));
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::onCutProcChanged (const Parameter& param, double newValue)
{
	auto index = static_cast<uint32_t> (param.toPlain (newValue));
	for (auto i = 0u; i < cutProcContainers.size (); ++i)
	{
		if (cutProcContainers[i])
		{
			cutProcContainers[i]->addAnimation (
			    "AlphaValueAnimation", new Animation::AlphaValueAnimation (index == i ? 1.f : 0.5f),
			    new Animation::CubicBezierTimingFunction (
			        Animation::CubicBezierTimingFunction::easyInOut (250)));
		}
	}
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::didOpen (VST3Editor* editor)
{
	editor->getFrame ()->registerMouseObserver (this);
	editor->setAllowedZoomFactors (zoomFactors);
	editor->setZoomFactor (editorZoom);
	if (auto param = getParameterByIndex (paramID (ParameterID::CutProc)))
		onCutProcChanged (*param, param->getNormalized ());
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::willClose (VST3Editor* editor)
{
	editor->getFrame ()->unregisterMouseObserver (this);
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::onMouseEvent (MouseEvent& event, CFrame* frame)
{
	auto& down = castMouseDownEvent (event);
	if (event.type != EventType::MouseDown || !down.buttonState.isLeft () || down.clickCount < 2)
		return;
	auto slider = dynamic_cast<CSlider*> (frame->getViewAt (event.mousePosition, GetViewOptions ().deep ()));
	if (!slider)
		return;
	slider->beginEdit ();
	slider->setValue (slider->getDefaultValue ());
	slider->valueChanged ();
	slider->endEdit ();
	event.consumed = true;
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::onZoomChanged (VST3Editor* editor, double newZoom)
{
	editorZoom = newZoom;
}

//------------------------------------------------------------------------
auto LivecutController::EditorDelegate::createCustomView (UTF8StringPtr name,
                                                          const UIAttributes& attributes,
                                                          const IUIDescription* description,
                                                          VST3Editor* editor) -> CView*
{
	if (name == std::string_view ("StepMinus") || name == std::string_view ("StepPlus"))
	{
		auto button = new StepButton (name == std::string_view ("StepPlus") ? 1 : -1, parameters);
		button->setListener (editor); // custom views are not wired to the editor automatically
		return button;
	}
	if (name == std::string_view ("HelpButton"))
		return new HelpButton (description->getBitmap ("help"), description->getFont ("head"), false);
	if (std::string_view (name).substr (0, 9) == "AlgoInfo_") // bitmap "algo_<group>"
		return new HelpButton (description->getBitmap ((std::string ("algo_") + (name + 9)).data ()),
		                       description->getFont ("head"), true);
	if (name == std::string_view ("Switch"))
	{
		auto sw = new SwitchView (description->getFont ("label"));
		sw->setListener (editor);
		return sw;
	}
	return nullptr;
}

//------------------------------------------------------------------------
auto LivecutController::EditorDelegate::verifyView (CView* view, const UIAttributes& attributes,
                                                    const IUIDescription* description,
                                                    VST3Editor* editor) -> CView*
{
	if (auto customViewName = attributes.getAttributeValue (IUIDescription::kCustomViewName))
	{
		if (*customViewName == "SetupMenu")
		{
			if (auto menu = dynamic_cast<VSTGUI::COptionMenu*> (view))
			{
				menu->setStyle (menu->getStyle () | VSTGUI::COptionMenu::kMultipleCheckStyle);
				auto labelItem = new VSTGUI::CMenuItem ("UI Zoom");
				labelItem->setEnabled (false);
				menu->addEntry (labelItem);
				for (auto zf : zoomFactors)
				{
					auto tag = static_cast<int32_t> (zf * 100);
					auto str = VSTGUI::toString (tag);
					str += " %";
					auto item = new VSTGUI::CCommandMenuItem (str);
					item->setTag (tag);
					item->setActions ([editor, zf] (auto) { editor->setZoomFactor (zf); },
					                  [this] (auto item) {
						                  bool checked = item->getTag () ==
						                                 static_cast<int32_t> (editorZoom * 100);
						                  item->setChecked (checked);
					                  });
					item->setChecked (zf == editorZoom);
					menu->addEntry (item);
				}
			}
		}
		else if (*customViewName == "CutProc11Container")
		{
			cutProcContainers[0] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "WarpCutContainer")
		{
			cutProcContainers[1] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "SqPusherContainer")
		{
			cutProcContainers[2] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "BeatAccentContainer")
		{
			cutProcContainers[3] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "MotifVariationContainer")
		{
			cutProcContainers[4] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "CallResponseContainer")
		{
			cutProcContainers[5] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "EuclidContainer")
		{
			cutProcContainers[6] = view;
			view->registerViewListener (this);
		}
		else if (*customViewName == "FreezeContainer")
		{
			cutProcContainers[7] = view;
			view->registerViewListener (this);
		}
	}
	return view;
}

//------------------------------------------------------------------------
void LivecutController::EditorDelegate::viewWillDelete (CView* view)
{
	view->unregisterViewListener (this);
	auto it2 = std::find (cutProcContainers.begin (), cutProcContainers.end (), view);
	if (it2 != cutProcContainers.end ())
		*it2 = nullptr;
}

#endif

//------------------------------------------------------------------------
} // Livecut
