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
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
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
		if (!dragging) // also called for plain hovering
			return;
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
			context->setFillColor (hover ? CColor (0xf2, 0x9a, 0x12) : CColor (0xff, 0xff, 0xff));
			context->setFrameColor ({0xf2, 0x9a, 0x12});
			context->setLineWidth (1.5);
			context->drawEllipse (r, kDrawFilledAndStroked);
			context->setFontColor (hover ? kBlackCColor : CColor (0xa8, 0x66, 0x0a));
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
// the Max parameter of a range slider: never drawn, it only carries the value and its host connection
class RangeMax : public CControl
{
public:
	RangeMax () : CControl ({0, 0, 1, 1}) {}
	void setValue (float v) override
	{
		CControl::setValue (v);
		if (owner)
			owner->invalid ();
	}
	void draw (CDrawContext*) override { setDirty (false); }
	CView* owner {nullptr};
	CLASS_METHODS_NOCOPY (RangeMax, CControl);
};

//------------------------------------------------------------------------
// two thumbs on one track: this control is the Min parameter, `max` the Max parameter
class RangeSlider : public CControl
{
public:
	static constexpr double trackW = 82., margin = 6.;

	RangeSlider (CFontRef font, const Steinberg::Vst::ParameterContainer& params)
	: CControl ({0, 0, 146, 14}), font (font), params (params)
	{
	}

	void draw (CDrawContext* context) override
	{
		auto r = getViewSize ();
		context->setDrawMode (kAntiAliasing);
		CRect track (r.left, r.top + 3, r.left + trackW, r.bottom - 3);
		context->setFillColor ({0xdd, 0xdd, 0xdd});
		context->setFrameColor ({0xc4, 0xc4, 0xc4});
		context->drawRect (track, kDrawFilledAndStroked);
		auto x0 = thumbX (getValueNormalized ()), x1 = thumbX (maxValue ());
		context->setFillColor ({0xf2, 0xa2, 0x2c});
		context->drawRect ({r.left + x0, track.top + 1, r.left + x1, track.bottom - 1}, kDrawFilled);
		context->setLineWidth (2.);
		context->setFrameColor ({0xd9, 0x89, 0x00});
		context->setFillColor (kWhiteCColor);
		for (auto x : {x0, x1})
			context->drawEllipse ({r.left + x - 5.5, r.top + 1.5, r.left + x + 5.5, r.bottom - 1.5},
			                      kDrawFilledAndStroked);
		context->setFont (font);
		context->setFontColor ({0x33, 0x33, 0x33});
		context->drawString (UTF8String (text ()), {r.left + trackW + 6, r.top, r.right, r.bottom}, kRightText);
		setDirty (false);
	}

	void onMouseDownEvent (MouseDownEvent& event) override
	{
		auto p = event.mousePosition; // in the parent's space, like getViewSize ()
		p.offset (-getViewSize ().left, -getViewSize ().top);
		if (!event.buttonState.isLeft () || p.x > trackW + 3)
			return;
		auto v = valueAt (p.x);
		auto lo = getValueNormalized (), hi = maxValue ();
		dragging = true;
		dragMax = v > lo && (v >= hi || v - lo > hi - v || lo == hi);
		target ().beginEdit ();
		move (v);
		event.consumed = true;
	}

	void onMouseMoveEvent (MouseMoveEvent& event) override
	{
		if (!dragging) // also called for plain hovering
			return;
		auto p = event.mousePosition; // in the parent's space, like getViewSize ()
		p.offset (-getViewSize ().left, -getViewSize ().top);
		move (valueAt (p.x));
		event.consumed = true;
	}

	void onMouseUpEvent (MouseUpEvent& event) override
	{
		if (!dragging)
			return;
		dragging = false;
		target ().endEdit ();
		event.consumed = true;
	}

	CLASS_METHODS_NOCOPY (RangeSlider, CControl);
	RangeMax* max {nullptr};

private:
	CControl& target () { return dragMax && max ? static_cast<CControl&> (*max) : *this; }
	float maxValue () const { return max ? max->getValueNormalized () : getValueNormalized (); }
	static double thumbX (double v) { return margin + v * (trackW - 2 * margin); }
	static double valueAt (double x) { return std::clamp ((x - margin) / (trackW - 2 * margin), 0., 1.); }

	void move (double v)
	{
		auto param = params.getParameter (static_cast<Steinberg::Vst::ParamID> (getTag ()));
		if (param && param->getInfo ().stepCount > 0)
			v = std::round (v * param->getInfo ().stepCount) / param->getInfo ().stepCount;
		target ().setValueNormalized (static_cast<float> (v));
		target ().valueChanged ();
	}

	// "lo - hi" in the parameters' own text; the unit is only shown once
	std::string text () const
	{
		auto str = [&] (int32_t tag, float v) {
			Steinberg::Vst::String128 s {};
			if (auto p = params.getParameter (static_cast<Steinberg::Vst::ParamID> (tag)))
				p->toString (v, s);
			std::string out;
			for (auto c : s)
				if (c == 0)
					break;
				else
					out += c < 128 ? static_cast<char> (c) : '?';
			return out;
		};
		// 22270 -> 22.3k, so that "Hz" ranges fit next to the track
		auto kilo = [] (std::string t) {
			auto n = std::atof (t.c_str ());
			if (std::fabs (n) < 10000.)
				return t;
			char b[16];
			std::snprintf (b, sizeof (b), "%.1fk", n / 1000.);
			return std::string (b);
		};
		auto lo = kilo (str (getTag (), getValueNormalized ()));
		while (!lo.empty () && !std::isdigit (static_cast<unsigned char> (lo.back ())) && lo.back () != 'k')
			lo.pop_back ();
		auto hi = kilo (str (max ? max->getTag () : getTag (), maxValue ()));
		return lo + (lo.size () + hi.size () > 9 ? "-" : " - ") + hi;
	}

	SharedPointer<CFontDesc> font;
	const Steinberg::Vst::ParameterContainer& params;
	bool dragMax {false}, dragging {false};
};

//------------------------------------------------------------------------
// the coloured dot in front of a card title; the colour is part of the view name
class DotView : public CView
{
public:
	DotView (CColor color) : CView ({0, 0, 9, 9}), color (color) {}
	void draw (CDrawContext* context) override
	{
		context->setDrawMode (kAntiAliasing);
		context->setFillColor (color);
		context->drawEllipse (getViewSize (), kDrawFilled);
		setDirty (false);
	}

private:
	CColor color;
};

//------------------------------------------------------------------------
// the orange "ACTIVE" mark on the selected cut style
class ActiveBadge : public CView
{
public:
	ActiveBadge (CFontRef font) : CView ({0, 0, 54, 14}), font (font) {}
	void draw (CDrawContext* context) override
	{
		auto r = getViewSize ();
		context->setDrawMode (kAntiAliasing);
		context->setFillColor ({0xf2, 0xa2, 0x2c});
		if (auto path = owned (context->createRoundRectGraphicsPath (r, 7.)))
			context->drawGraphicsPath (path, CDrawContext::kPathFilled);
		context->setFont (font);
		context->setFontColor ({0x5a, 0x3a, 0x00});
		context->drawString ("ACTIVE", r, kCenterText);
		setDirty (false);
	}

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
	std::fill (badges.begin (), badges.end (), nullptr);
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
		if (badges[i])
			badges[i]->setVisible (index == i);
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
	if (std::string_view (name).substr (0, 9) == "AlgoInfo_") // round "i": only its tooltip, no popup
		return new HelpButton (nullptr, description->getFont ("head"), true);
	if (name == std::string_view ("RangeLo"))
	{
		lastRange = new RangeSlider (description->getFont ("label"), parameters);
		lastRange->setListener (editor);
		return lastRange;
	}
	if (name == std::string_view ("RangeHi") && lastRange) // always created right after its RangeLo
	{
		auto hi = new RangeMax ();
		hi->owner = lastRange;
		hi->setListener (editor);
		lastRange->max = hi;
		return hi;
	}
	if (std::string_view (name).substr (0, 4) == "Dot_")
		return new DotView (CColor (static_cast<uint8_t> (std::stoi (std::string (name + 4, 2), nullptr, 16)),
		                            static_cast<uint8_t> (std::stoi (std::string (name + 6, 2), nullptr, 16)),
		                            static_cast<uint8_t> (std::stoi (std::string (name + 8, 2), nullptr, 16))));
	if (std::string_view (name).substr (0, 12) == "ActiveBadge_")
	{
		auto badge = new ActiveBadge (description->getFont ("label"));
		badges[name[12] - '0'] = badge;
		return badge;
	}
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
		else if (*customViewName == "ScatterContainer")
		{
			cutProcContainers[8] = view;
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
	auto it3 = std::find (badges.begin (), badges.end (), view);
	if (it3 != badges.end ())
		*it3 = nullptr;
	if (view == lastRange)
		lastRange = nullptr;
}

#endif

//------------------------------------------------------------------------
} // Livecut
