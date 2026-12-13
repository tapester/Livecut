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
	// euclid: 3 hits on 8 steps start cuts at steps 0, 3 and 6
	{
		EuclidCutProc proc;
		proc.SetHits (3);
		std::vector<CutInfo> cuts;
		long block = 0;
		proc.ChooseCuts (cuts, block, 0, 64, 8, 100.);
		if (block != 8 || cuts.size () != 3 || cuts[0].size != 300 || cuts[1].size != 300 || cuts[2].size != 200)
		{
			std::printf ("euclid pattern wrong\n");
			return 1;
		}
		proc.SetRotation (1); // pattern moves one step: cuts start at 0 (pickup of 1 step), 1, 4, 7
		cuts.clear ();
		proc.ChooseCuts (cuts, block, 0, 64, 8, 100.);
		if (cuts.size () != 4 || cuts[0].size != 100)
		{
			std::printf ("euclid rotation wrong\n");
			return 1;
		}
	}
	// freeze: four equal repeats filling two beats, each quieter than the one before
	{
		FreezeCutProc proc;
		proc.SetHold (2);
		proc.SetDecay (1.f); // -12 dB per repeat
		proc.SetShorten (0.f);
		std::vector<CutInfo> cuts;
		long block = 0;
		proc.ChooseCuts (cuts, block, 0, 64, 16, 100.);
		long total = 0;
		for (auto& c : cuts)
			total += c.size;
		if (block != 8 || cuts.size () != 4 || total != 800 || !(cuts[1].amp < 0.26f && cuts[1].amp > 0.24f) ||
		    !(cuts[2].amp < cuts[1].amp))
		{
			std::printf ("freeze wrong\n");
			return 1;
		}
	}
	// scatter: eight half-beat slices; each replays a grid position that was recorded before it starts
	for (float spread : {0.f, 1.f})
	{
		ScatterCutProc proc;
		proc.SetGrain (2);
		proc.SetSpread (spread);
		std::vector<CutInfo> cuts;
		long block = 0, total = 0, last = 0;
		for (int round = 0; round < 50; ++round)
		{
			proc.ChooseCuts (cuts, block, 0, 64, 16, 100.);
			total = 0;
			for (size_t i = 0; i < cuts.size (); ++i)
			{
				const auto& c = cuts[i];
				const bool ok = c.offset % 100 == 0 && (i == 0 ? c.offset == 0 : c.offset + c.length <= total) &&
				                (spread > 0.f || c.offset == 0);
				if (!ok)
				{
					std::printf ("scatter offset wrong: cut %d offset %ld start %ld\n", int (i), c.offset, total);
					return 1;
				}
				total += c.size;
				last = std::max (last, c.offset);
			}
			if (block != 16 || cuts.size () != 8 || total != 1600)
			{
				std::printf ("scatter layout wrong\n");
				return 1;
			}
		}
		if ((spread > 0.f) != (last > 0)) // spread 1 must reach beyond the start sometime
		{
			std::printf ("scatter spread has no effect\n");
			return 1;
		}
	}
	// call and response must alternate across one-bar phrases
	{
		CallResponseCutProc proc;
		proc.SetMinPan (-0.5f);
		proc.SetMaxPan (0.5f);
		proc.SetAlternateEvery (1);
		std::vector<CutInfo> cuts;
		long block = 0;
		proc.ChooseCuts (cuts, block, 0, 16, 16, 100.); // phrase 1, bar 0: call
		const float call = cuts[0].pan;
		cuts.clear ();
		proc.ChooseCuts (cuts, block, 0, 16, 16, 100.); // phrase 2 starts: bar 1 is the response
		if (call != -0.5f || cuts[0].pan != 0.5f)
		{
			std::printf ("call/response does not run across phrases\n");
			return 1;
		}
	}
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
	// scatter: the second cut starts 60 samples into the recorded block, not at its beginning
	{
		LivePlayer player;
		std::vector<CutInfo> cuts (2);
		for (auto& c : cuts)
			c.size = c.length = 100;
		cuts[1].offset = 60;
		cuts[1].length = 40; // the recording must cover 60 + 40 samples
		player.OnBlock (cuts);
		float out[200], r;
		for (int i = 0; i < 200; ++i)
			player.tick (out[i], r, i < 100 ? i / 100.f : 0.f, 0.f);
		if (!(out[120] > 0.55f && out[120] < 0.85f)) // ~0.60 + 20/100 of the ramp
		{
			std::printf ("scatter offset not replayed: %f\n", out[120]);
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
	for (int proc = 0; proc < 9; ++proc) // every cut style, including Scatter
	{
		Kernel kernel;
		kernel.setCutProc (proc);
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
			std::printf ("subdiv %u proc %d: mostly silent\n", unsigned (subDiv), proc);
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
	// with crusher and comb on (both types), the output stays finite and bounded
	for (bool combType : {false, true})
	{
		Kernel kernel;
		kernel.setBitcrusher (true);
		kernel.setComb (true);
		kernel.setCombType (combType);
		kernel.setMinBits (1);
		kernel.setMaxBits (4);
		kernel.setCombFeedback (0.9);
		kernel.setSubDiv (16);
		Kernel::TimeInfo time;
		time.playing = true;
		float in[512], left[512], right[512];
		for (int i = 0; i < 512; ++i)
			in[i] = 0.5f * std::sin (i * 0.1f);
		for (int b = 0; b < 2000; ++b)
		{
			time.ppqPos = b * 512 / 44100. * 2;
			kernel.process ({in, in}, {left, right}, 512, time);
			for (int i = 0; i < 512; ++i)
			{
				if (!std::isfinite (left[i]) || !std::isfinite (right[i]) ||
				    std::fabs (left[i]) > 2.f || std::fabs (right[i]) > 2.f)
				{
					std::printf ("fx on: unbounded output (combType %d)\n", int (combType));
					return 1;
				}
			}
		}
	}
	return 0;
}
