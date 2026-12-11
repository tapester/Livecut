#include "dspkernel.h"
#include <cstdio>
#include <string_view>

using namespace Livecut;

constexpr std::u16string_view name (ParameterID id) { return parameterDescriptions[paramID (id)].name; }
static_assert (name (ParameterID::MinPhrase) == u"Min Phrase");
static_assert (name (ParameterID::MaxPhrase) == u"Max Phrase");
static_assert (name (ParameterID::CutProc11MinRepeat) == u"CutProc11 Min Repeat");
static_assert (name (ParameterID::CutProc11MaxRepeat) == u"CutProc11 Max Repeat");
static_assert (std::u16string_view (CombTypeStrings[Comb::FeedForward]) == u"FeedFwd");

// every SubDiv plays the input most of the time
int main ()
{
	// accent envelope: weak beats and split halves are quieter, strong beats keep full level
	{
		BeatAccentCutProc proc;
		proc.SetAccentStrength (1.f);
		proc.SetDepth (1.f); // -18 dB
		std::vector<CutInfo> cuts;
		long block = 0;
		proc.ChooseCuts (cuts, block, 0, 64, 16, 100.);
		if (cuts.size () != 2 || cuts[0].amp != 1.f || cuts[1].amp > 0.13f || cuts[1].amp < 0.12f)
		{
			std::printf ("accent envelope wrong\n");
			return 1;
		}
	}
	// reverse: with chance 1 the second cut replays the start of the block backwards
	{
		LivePlayer player;
		player.SetReverseChance (1.f);
		std::vector<CutInfo> cuts (2);
		for (auto& c : cuts)
			c.size = c.length = 100;
		player.OnBlock (cuts);
		float out[200], r;
		for (int i = 0; i < 200; ++i)
			player.tick (out[i], r, i < 100 ? i / 100.f : 0.f, 0.f);
		if (!(out[110] > out[150] && out[150] > out[190]) || !(out[50] > out[10]))
		{
			std::printf ("reverse cut not reversed\n");
			return 1;
		}
	}
	// new algorithms: plain cut = Min pan/pitch, second half of a split = Max
	{
		BeatAccentCutProc proc;
		proc.SetAccentStrength (1.f);
		proc.SetMinPan (-0.5f);
		proc.SetMaxPan (0.5f);
		proc.SetMinDetune (-100.f);
		proc.SetMaxDetune (100.f);
		std::vector<CutInfo> cuts;
		long block = 0;
		proc.ChooseCuts (cuts, block, 0, 64, 16, 100.); // beat 1 is accented, split in two
		if (cuts.size () != 2 || cuts[0].pan != -0.5f || cuts[0].cents != -100.f || cuts[1].pan != 0.5f ||
		    cuts[1].cents != 100.f)
		{
			std::printf ("beat accent pan/pitch roles wrong\n");
			return 1;
		}
	}
	for (auto subDiv : SubDivValues)
	{
		Kernel kernel;
		kernel.setComb (false);
		kernel.setBitcrusher (false);
		kernel.setSubDiv (subDiv);
		Kernel::TimeInfo time;
		time.playing = true;
		float in[512], left[512], right[512];
		std::fill_n (in, 512, 0.5f);
		long silent = 0;
		constexpr int blocks = 4000;
		for (int b = 0; b < blocks; ++b)
		{
			time.ppqPos = b * 512 / 44100. * 2; // 120 bpm
			kernel.process ({in, in}, {left, right}, 512, time);
			silent += std::count (left, left + 512, 0.f);
		}
		if (silent > blocks * 512 / 4)
		{
			std::printf ("subdiv %u: mostly silent\n", unsigned (subDiv));
			return 1;
		}
	}
	// changing SubDiv while playing must not leave a stale phrase that mutes the output
	{
		Kernel kernel;
		kernel.setComb (false);
		kernel.setBitcrusher (false);
		kernel.setSubDiv (6);
		Kernel::TimeInfo time;
		time.playing = true;
		float in[512], left[512], right[512];
		std::fill_n (in, 512, 0.5f);
		long silent = 0;
		for (int b = 0; b < 2000; ++b)
		{
			if (b == 1000)
				kernel.setSubDiv (16);
			time.ppqPos = b * 512 / 44100. * 2;
			kernel.process ({in, in}, {left, right}, 512, time);
			if (b >= 1000)
				silent += std::count (left, left + 512, 0.f);
		}
		if (silent > 1000 * 512 / 4)
		{
			std::printf ("subdiv change: mostly silent\n");
			return 1;
		}
	}
	// a loop shorter than a bar (the playhead keeps jumping back) still produces cuts
	{
		Kernel kernel;
		kernel.setComb (false);
		kernel.setBitcrusher (false);
		kernel.setSubDiv (8);
		Kernel::TimeInfo time;
		time.playing = true;
		float in[512], left[512], right[512];
		std::fill_n (in, 512, 0.5f);
		long silent = 0;
		for (int b = 0; b < 2000; ++b)
		{
			time.ppqPos = std::fmod (b * 512 / 44100. * 2, 1.); // 1 beat loop at 120 bpm
			kernel.process ({in, in}, {left, right}, 512, time);
			silent += std::count (left, left + 512, 0.f);
		}
		if (silent > 2000 * 512 / 4)
		{
			std::printf ("short loop: mostly silent\n");
			return 1;
		}
	}
	return 0;
}
