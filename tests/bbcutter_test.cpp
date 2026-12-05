#include "BBCutter.h"
#include <cstdio>

int main()
{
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
