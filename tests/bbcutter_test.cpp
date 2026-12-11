#include "BBCutter.h"
#include "DelayLine.h"
#include <cstdio>
#include <new>

static long allocations = 0;
void* operator new(std::size_t n) { ++allocations; if(void *p = std::malloc(n)) return p; throw std::bad_alloc(); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

#define CHECK(c, msg) if(!(c)) { std::printf("%s\n", msg); return 1; }

static int testLinearInterpolation()
{
  float data[16] = {};
  data[11] = 10.f;
  data[12] = 30.f;
  CHECK(std::fabs(linear_interpolation(data, 15, 10.7f)-7.f)<0.001f,
        "linear interpolation rounded its sample position");
  return 0;
}

// every SQPusher block has a length and cuts; a fill covers its bar and every block is filled with audio
static int testSQPusher()
{
  const long subdivs[] = {2,4,6,8,12,16,18,24,32};
  for(long subdiv : subdivs)
    for(int run=0; run<500; ++run)
    {
      SQPusherCutProc proc;
      const double spu = 48000.0/subdiv;
      long used = 0;
      for(int call=0; used<subdiv; ++call)
      {
        CHECK(call<2*subdiv+8, "SQPusher: fill does not reach the end of the bar");
        std::vector<CutInfo> cuts;
        long units = 0;
        // the first call is at the start of the last bar, which starts a fill
        proc.ChooseCuts(cuts, units, used, subdiv, subdiv, spu);
        CHECK(units>0, "SQPusher: block without length");
        CHECK(!cuts.empty(), "SQPusher: fill step without cuts");
        double audio = 0;
        for(const CutInfo &c : cuts) audio += c.size;
        CHECK(audio >= 0.97*units*spu, "SQPusher: gap inside a block");
        used += units;
      }
    }
  return 0;
}

static int checkCutProcedure(CutProc &proc, long subdiv, const char *name)
{
  const long totalunits = 4*subdiv;
  long unitsdone = 0;
  while(unitsdone < totalunits)
  {
    std::vector<CutInfo> cuts;
    long unitsinblock = 0;
    proc.ChooseCuts(cuts, unitsinblock, unitsdone, totalunits,
                    subdiv, 48000.0/subdiv);
    if(cuts.empty() || unitsinblock <= 0 || unitsinblock > totalunits-unitsdone)
    {
      std::printf("%s subdiv %ld: invalid block\n", name, subdiv);
      return 1;
    }
    for(const CutInfo &cut : cuts)
    {
      if(cut.size <= 0 || cut.length <= 0)
      {
        std::printf("%s subdiv %ld: non-positive cut length\n", name, subdiv);
        return 1;
      }
    }
    unitsdone += unitsinblock;
  }
  return 0;
}

static int testAllCutProcedures()
{
  const long subdivs[] = {6,8,12,16,18,24,32};
  const char *names[] = {"CutProc11", "WarpCutProc", "SQPusherCutProc",
                         "BeatAccent", "MotifVariation", "CallResponse"};
  for(long subdiv : subdivs)
    for(long seed=0; seed<16; ++seed)
    {
      CutProc11 cutProc11;
      WarpCutProc warpCutProc;
      SQPusherCutProc sqPusherCutProc;
      BeatAccentCutProc beatAccent;
      MotifVariationCutProc motifVariation;
      CallResponseCutProc callResponse;
      CutProc *procs[] = {&cutProc11, &warpCutProc, &sqPusherCutProc,
                          &beatAccent, &motifVariation, &callResponse};
      for(int i=0; i<6; ++i)
      {
        Math::randomseed(subdiv*100 + seed*3 + i);
        if(checkCutProcedure(*procs[i], subdiv, names[i]))
          return 1;
      }
    }
  return 0;
}

// an unpitched cut after a pitched one plays the recorded input again
static int testPitch()
{
  LivePlayer player;
  player.SetFade(1);
  std::vector<CutInfo> cuts(3);
  for(CutInfo &c : cuts) c.size = c.length = 100;
  cuts[1].cents = 1200;
  player.OnBlock(cuts);
  float l=0, r=0;
  for(int i=0; i<=250; ++i)
    player.tick(l, r, float(i), float(i));
  CHECK(std::fabs(l-50.f)<0.1f, "pitched audio stuck to the next cut");
  return 0;
}

static int testNoAllocations()
{
  LivePlayer player;
  BBCutter cutter(player);
  cutter.SetMinDetune(-1200);
  cutter.SetMaxDetune(1200);
  cutter.SetStutterArea(1);
  cutter.SetStutterChance(0.5);
  cutter.SetMaxPhraseLength(8);
  cutter.SetSubdiv(32);
  cutter.SetTimeInfos(40, 4, 4, 48000);
  const long before = allocations;
  for(long proc=0; proc<6; ++proc)
  {
    cutter.SetCutProc(proc);
    for(long i=0; i<20000; ++i)
    {
      cutter.SetPosition(i/32, i%32);
      float l, r;
      for(int s=0; s<8; ++s) player.tick(l, r, 1.f, 1.f);
    }
  }
  CHECK(allocations==before, "memory allocated while playing");
  return 0;
}

int main()
{
  if(testLinearInterpolation() || testSQPusher() || testAllCutProcedures()
     || testPitch() || testNoAllocations())
    return 1;

  // a draw equal to the weight total (all zero forces it) must not read past the table
  long values[] = {1, 2, 99};
  double weights[] = {0, 0};
  if(Math::wchoose(values, weights, 2) != 2)
  {
    std::printf("wchoose read past the end of its table\n");
    return 1;
  }

  LivePlayer player;
  BBCutter cutter(player);

  // 1/8 with subdiv 6 used to divide by zero
  cutter.SetSubdiv(6);
  cutter.SetTimeInfos(120, 1, 8, 48000);
  for(long i=0; i<24; ++i)
    cutter.SetPosition(i/6, i%6);

  // a 3/4 bar at 120 bpm is 72000 samples, so 9000 per step at subdiv 8
  cutter.SetSubdiv(8);
  cutter.SetTimeInfos(120, 3, 4, 48000);
  if(cutter.SamplesPerUnit() != 9000.0)
  {
    std::printf("3/4: %f samples per step, expected 9000\n", cutter.SamplesPerUnit());
    return 1;
  }
  return 0;
}
