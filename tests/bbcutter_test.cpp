#include "BBCutter.h"

int main()
{
  LivePlayer player;
  BBCutter cutter(player);

  // 1/8 with subdiv 6 used to divide by zero
  cutter.SetSubdiv(6);
  cutter.SetTimeInfos(120, 1, 8, 48000);
  for(long i=0; i<24; ++i)
    cutter.SetPosition(i/6, i%6);
  return 0;
}
