/*
 This file is part of Livecut
 Copyright 2003 by Remy Muller.
 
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

#include "BBCutter.h"

//-------------------------------------------------------------------------------
CutInfo::CutInfo()
: size(0)
, length(0)
, pan(0.f)
, amp(1.f)
, cents(0.f)
{
}

CutProc::CutProc()
: minamp(1.f)
, maxamp(1.f)
, minpan(0.5f)
, maxpan(0.5f)
, mindetune(0.f)
, maxdetune(0.f)
, dutycycle(1.f)
, filldutycycle(1.f)
, maxphraselength(4)
, minphraselength(1)
{
}

CutProc::~CutProc() {}

void CutProc::SetMinAmp(float v) { minamp = v;}
void CutProc::SetMaxAmp(float v) { maxamp = v;}
void CutProc::SetMinPan(float v) { minpan = v;}
void CutProc::SetMaxPan(float v) { maxpan = v;}
void CutProc::SetMinDetune(float v) { mindetune = v;}
void CutProc::SetMaxDetune(float v) { maxdetune = v;}
void CutProc::SetDutyCycle(float v) { dutycycle = v;}
void CutProc::SetFillDutyCycle(float v) { filldutycycle = v;}
void CutProc::SetMinPhraseLength(long v) { minphraselength = v;}
void CutProc::SetMaxPhraseLength(long v) { maxphraselength = v;}

long CutProc::ChoosePhraseLength()
{
  return Math::randominteger(minphraselength,maxphraselength);
}

void CutProc::ChooseCuts(std::vector<CutInfo> &cuts,
                         long &unitsinblock,
                         long unitsdone,
                         long totalunits,
                         long subdiv,
                         double spu)
{
}

//-------------------------------------------------------------------------------
long CutProc11::ChooseRepeats()
{
  return Math::randominteger(minrepeats,maxrepeats);
}

long CutProc11::ChooseUnitsInCut(long subdiv)
{	// units = 2*x+1 , x is natural // 1 <= 2*x + 1 <= subdiv/2+1
  return 2*long(Math::randomfloat(0.f, float(subdiv)/4.f)+0.5f) + 1;
}

CutProc11::CutProc11()
: stutterchance(1.f)
, stutterarea(0.5f)
, minrepeats(1)
, maxrepeats(2)
{
}

void CutProc11::SetStutterChance(float v) { stutterchance = v;}
void CutProc11::SetStutterArea(float v) { stutterarea = v;}
void CutProc11::SetMinRepeats(long v) { minrepeats = v+1;} //not repeats actually but occurences
void CutProc11::SetMaxRepeats(long v) { maxrepeats = v+1;}

void CutProc11::ChooseCuts(std::vector<CutInfo> &cuts,
                           long &unitsinblock,
                           long unitsdone,
                           long totalunits,
                           long subdiv,
                           double spu)
{
  const long unitsleft = totalunits-unitsdone;
  long unitsincut = 1;
  long repeats = 1;
  
  if( float(unitsleft)/float(subdiv) < stutterarea &&
     Math::randomfloat(0.0, 1.0) < stutterchance) //end of phrase stutter
  {
    long numbers[] = { 1, 2, 3, 4, 6, 8 };
    double probs[]  = { 0.4, 0.3, 0.1, 0.1, 0.05, 0.05 };
    long multiplier = Math::wchoose(numbers,probs,6);
    repeats=unitsleft*multiplier;
    double unitsinthiscut= 1.0/multiplier;
    unitsinblock = repeats*unitsinthiscut;
    cuts.resize(repeats);
    const float startpan    = Math::randomfloat(minpan,maxpan);
    const float endpan      = Math::randomfloat(minpan,maxpan);
    const float startamp    = Math::randomfloat(minamp,maxamp);
    const float endamp      = Math::randomfloat(minamp,maxamp);
    const float startdetune = 0.f;
    const float enddetune   = Math::randomfloat(mindetune,maxdetune);
    
    for(int i=0;i<repeats;i++)
    {
      const float phase = float(i)/float(repeats);
      const long cutlength = long(unitsinthiscut*spu);
      cuts[i].size = cutlength;
      cuts[i].length = long(float(cutlength)*filldutycycle);
      cuts[i].pan = startpan + (endpan-startpan)*phase;
      cuts[i].amp = startamp + (endamp-startamp)*phase;
      cuts[i].cents = startdetune + (enddetune-startdetune)*phase;
    }
  }
  else
  {
    unitsincut	= ChooseUnitsInCut(subdiv);
    repeats = ChooseRepeats();
    
    while(unitsincut>unitsleft) {unitsincut -= 2;}
    if(unitsincut<0)			 {unitsincut = 0;}
    
    while((repeats*unitsincut)>unitsleft)
    {
      if(repeats>1)
      {
        repeats--;
      }
      else if(unitsleft<=(subdiv/2+1))
      {
        unitsincut=unitsleft;
        repeats=1;
      }
      else
      {
        unitsincut=1; //shouldn't happen
        repeats=1;
      }
    }
    unitsinblock = repeats*unitsincut;
    cuts.resize(repeats);
    for(int i=0;i<repeats;i++)
    {
      cuts[i].size = long(unitsincut*spu);
      //quantize cut dutycycle to match cuts to units
      //cuts[i].length = long(double(std::max(long(dutycycle*unitsincut),1L))*spu);
      cuts[i].length = long(dutycycle*unitsincut*spu);
      cuts[i].amp = Math::randomfloat(minamp,maxamp);
    }
  }
}

//-------------------------------------------------------------------------------
long WarpCutProc::ChooseRepeats(float beatsinblock)
{
  long repeatsarray[] = {4,8,16,32};
  
  if(beatsinblock<1.f)
    return repeatsarray[Math::randominteger(0,2)];
  else
    return repeatsarray[Math::randominteger(1,3)];
}

long WarpCutProc::ChooseBlockSize()
{
  long blockarray[] = {1,2,4};
  double blockprobs[]  = {0.5,0.4,0.1};
  return Math::wchoose(blockarray,blockprobs,3);
}

WarpCutProc::WarpCutProc()
: straightchance(0.5)
, regularchance(0.7)
, ritardchance(0.6)
, accel(0.9)
{
}

void WarpCutProc::SetStraightChance(float chance) { straightchance = chance;}
void WarpCutProc::SetRegularChance(float chance) { regularchance = chance;}
void WarpCutProc::SetRitardChance(float chance) { ritardchance = chance;}
void WarpCutProc::SetAccel(float v) { accel = v;}

void WarpCutProc::ChooseCuts(std::vector<CutInfo> &cuts,
                             long &unitsinblock,
                             long unitsdone,
                             long totalunits,
                             long subdiv,
                             double spu)
{
  const long unitsleft = totalunits-unitsdone;
  long repeats = 1;
  unitsinblock = ChooseBlockSize();
  if(unitsinblock>unitsleft)
    unitsinblock = unitsleft;
  
  if(Math::randomfloat(0.0, 1.0)< straightchance)
  {
    double temp = double(unitsinblock)/double(repeats);
    cuts.resize(repeats);
    for(int i=0;i<repeats;i++)
    {
      long l = long(spu*temp);
      cuts[i].size = l;
      //quantize cut dutycycle to match cuts to units
      cuts[i].length = long(double(std::max(long(dutycycle*temp),1L))*spu);
      cuts[i].amp = Math::randomfloat(minamp,maxamp);
    }
  }
  else
  {
    repeats = ChooseRepeats(float(unitsinblock)/float(subdiv));
    const float startpan    = Math::randomfloat(minpan,maxpan);
    const float endpan      = Math::randomfloat(minpan,maxpan);
    const float startamp    = Math::randomfloat(minamp,maxamp);
    const float endamp      = Math::randomfloat(minamp,maxamp);
    const float startdetune = 0.f; //Math::randomfloat(mindetune,maxdetune);
    const float enddetune   = Math::randomfloat(mindetune,maxdetune);
    
    if(Math::randomfloat(0.0, 1.0)< regularchance)
    {
      //long repeatsarray[] = {4,6,8,12,16,18,24,32};
      //repeats = repeatsarray[Math::randominteger(0,7)];
      double temp = double(unitsinblock)/double(repeats);
      cuts.resize(repeats);
      for(int i=0;i<repeats;i++)
      {
        const float phase = float(i)/float(repeats);
        long l = long(spu*temp+0.5);
        cuts[i].size = l;
        cuts[i].length = long(float(l)*filldutycycle);
        cuts[i].pan = startpan + (endpan-startpan)*phase;
        cuts[i].amp = startamp + (endamp-startamp)*phase;
        cuts[i].cents = startdetune + (enddetune-startdetune)*phase;
      }
    }
    else //accel
    {
      double temp = unitsinblock*(1.0-double(accel))/(1.0-pow(double(accel),double(repeats)));
      cuts.resize(repeats);
      for(int i=0;i<repeats;i++)
      {
        const float phase = float(i)/float(repeats);
        long l = long(spu*temp*(pow(double(accel),double(i))));
        cuts[i].size = l;
        cuts[i].length = long(float(l)*filldutycycle);
        cuts[i].pan = startpan + (endpan-startpan)*phase;
        cuts[i].amp = startamp + (endamp-startamp)*phase;
        cuts[i].cents = startdetune + (enddetune-startdetune)*phase;
      }
      if(Math::randomfloat(0.0, 1.0)< ritardchance)
        std::reverse(cuts.begin(),cuts.end());
    }
  }
}

//-------------------------------------------------------------------------------
SQPusherCutProc::SQPusherCutProc()
: activity(0.1)
, fill(false)
, fillnumber(0)
, fillpos(0)
{
  sqpusherinit();
}

void SQPusherCutProc::SetActivity(float v)
{
  activity=v;
}

void SQPusherCutProc::sqpusherinit()
{
  //boring manual initialisation
  cs.resize(13);
  
  cs[0].resize(2);
  cs[0][0].push_back(0.75);cs[0][0].push_back(0.75);cs[0][0].push_back(0.75);cs[0][0].push_back(0.75);
  cs[0][1].push_back(1.0);
  
  cs[1].resize(3);
  cs[1][0].push_back(0.5);cs[1][0].push_back(1.0);
  cs[1][1].push_back(1.0);
  cs[1][2].push_back(1.0);cs[1][2].push_back(0.5);
  
  cs[2].resize(3);
  cs[2][0].push_back(0.5);
  cs[2][1].push_back(1.0); cs[2][1].push_back(1.0); cs[2][1].push_back(1.0);
  cs[2][2].push_back(0.5);
  
  cs[3].resize(5);
  cs[3][0].push_back(0.571429 );
  cs[3][1].push_back(0.571429 );  cs[3][1].push_back(0.571429 );
  cs[3][2].push_back(0.571429 );  cs[3][2].push_back(0.571429 );
  cs[3][3].push_back(0.571429 );
  cs[3][4].push_back(0.285714 );  cs[3][4].push_back(0.285716 );
  
  cs[4].resize(3);
  cs[4][0].push_back(1.0); cs[4][0].push_back(0.5);
  cs[4][1].push_back(1.0); cs[4][1].push_back(0.5);
  cs[4][2].push_back(0.5); cs[4][2].push_back(0.5);
  
  cs[5].resize(3);
  cs[5][0].push_back(0.5);cs[5][0].push_back(0.5);
  cs[5][1].push_back(0.66);cs[5][1].push_back(0.67); cs[5][1].push_back(0.67);
  cs[5][2].push_back(1.0);
  
  cs[6].resize(4);
  cs[6][0].push_back(0.34);
  cs[6][1].push_back(0.33);  cs[6][1].push_back(0.33);
  cs[6][2].push_back(0.34);  cs[6][2].push_back(0.33);
  cs[6][3].push_back(2.33);
  
  cs[7].resize(4);
  cs[7][0].push_back(1.4);
  cs[7][1].push_back(0.4);cs[7][1].push_back(0.4);
  cs[7][2].push_back(0.6);cs[7][2].push_back(0.2);
  cs[7][3].push_back(1.0);
  
  cs[8].resize(3);
  cs[8][0].push_back(0.167);cs[8][0].push_back(0.167);cs[8][0].push_back(0.166);
  cs[8][1].push_back(1.0);cs[8][1].push_back(1.0);cs[8][1].push_back(1.0);
  cs[8][2].push_back(0.5);
  
  cs[9].resize(2);
  cs[9][0].push_back(1.5);  cs[9][0].push_back(0.5);  cs[9][0].push_back(1.0);
  cs[9][1].push_back(0.25); cs[9][1].push_back(0.25); cs[9][1].push_back(0.25); cs[9][1].push_back(0.25);
  
  cs[10].resize(4);
  cs[10][0].push_back(0.2);cs[10][0].push_back(0.2);
  cs[10][1].push_back(0.4);cs[10][1].push_back(0.4);
  cs[10][2].push_back(0.4);cs[10][2].push_back(0.4);
  cs[10][3].push_back(2.0);
  
  cs[11].resize(2);
  cs[11][0].push_back(0.75);cs[11][0].push_back(0.75);cs[11][0].push_back(1.0);
  cs[11][1].push_back(0.25);cs[11][1].push_back(0.25);cs[11][1].push_back(0.25);cs[11][1].push_back(0.25);cs[11][1].push_back(0.25);cs[11][1].push_back(0.25);
  
  cs[12].resize(5);
  cs[12][0].push_back(0.5);cs[12][0].push_back(1.0);
  cs[12][1].push_back(0.5);
  cs[12][2].push_back(0.125);cs[12][2].push_back(0.125);cs[12][2].push_back(0.125);cs[12][2].push_back(0.125);
  cs[12][3].push_back(1.0);
  cs[12][4].push_back(0.167); cs[12][4].push_back(0.167); cs[12][4].push_back(0.166);
}

long SQPusherCutProc::ChoosePhraseLength()
{
  fill = false;
  return CutProc::ChoosePhraseLength();
}

void SQPusherCutProc::ChooseCuts(std::vector<CutInfo> &cuts,
                                 long &unitsinblock,
                                 long unitsdone,
                                 long totalunits,
                                 long subdiv,
                                 double spu)
{
  const long unitsleft = subdiv - (unitsdone%subdiv); //one bar at a time
  double done = double(unitsdone)/double(subdiv);
  long phrase  = long(done);                   //{0,1,2,3} bars
  long barpos  = long(done*4.0) % 4;           //{0,1,2,3} beats
  long beatpos = long(done*16.0)%4;           //position inside beat {0,1,2,3} semiquaver
  long quaver = long(done*8.0) % 8;	         //quaver inside bar
  //quaver = (long(done*8.0)*2) % 8;
  double barprop = double(barpos)/4.0;
  double sqweights[]= {0.0, 0.3, 0.0, 0.5, 0.7, 0.8, 0.9, 0.6};
  double sqchance = sqweights[quaver]*activity;
  double spb = spu*double(subdiv)/4.0;        //samplesperbeat
  
  if((totalunits-unitsdone) == subdiv)
  {
    fill = true;
    fillnumber = Math::randominteger(0,12);
    fillpos=0;
    fillunits=0;
    fillbeats=0.0;
  }
  
  if(fill==true)
  {
    if(fillpos<cs[fillnumber].size())
    {
      cuts.resize(cs[fillnumber][fillpos].size());
      double beatsdone = 0.0;
      for(int i=0;i<cuts.size();i++)
      {
        const float phase = float(i)/float(cuts.size());
        beatsdone += cs[fillnumber][fillpos][i];
        long l = long(spb * cs[fillnumber][fillpos][i]);
        cuts[i].size = l;
        cuts[i].length = long(spb * cs[fillnumber][fillpos][i] * filldutycycle);
        cuts[i].pan = Math::randomfloat(minpan,maxpan);
        cuts[i].amp = Math::randomfloat(minamp,maxamp);
        cuts[i].cents = Math::randomfloat(mindetune,maxdetune);
      }
      // round the running total, so the blocks of a fill add up to exactly one bar
      fillbeats += beatsdone;
      unitsinblock = std::max(1L, std::lround(double(subdiv)*fillbeats/4.0) - fillunits);
      fillunits += unitsinblock;
      // stretch the step to the whole units it occupies; it is 1.0 when the grid is fine enough
      const double stretch = double(unitsinblock)*spu/(spb*beatsdone);
      for(auto &cut : cuts)
      {
        cut.size = long(double(cut.size)*stretch);
        cut.length = long(double(cut.length)*stretch);
      }
      if(unitsinblock>unitsleft)
        unitsinblock=unitsleft; //will automatically interrupt cutsequence before its end
      fillpos++;
      return;
    }
    else
    {
      fill = false;
      fillpos=0;
    }
  }
  
  {
    long temp = 1 + 2*Math::randominteger(0,1);
    if(beatpos == 2)
      temp=1;
    
    // temp quavers, but at least one grid unit; the cuts then fill the block so a coarse
    // or odd SubDiv (2, 4, 6, 12) leaves no gap. Unchanged where temp*subdiv/8 is whole.
    const long nominal = std::max(1L, std::lround(temp*subdiv/8.0));
    unitsinblock = std::min(nominal, unitsleft); // a clipped block interrupts its cuts

    const bool semi = Math::randomfloat(0.0,1.0) < sqchance; // 2*temp semiquavers
    const long n = semi ? temp*2 : temp;
    const long l = long(double(nominal)*spu/double(n));
    cuts.resize(n);
    for(int i=0;i<cuts.size();i++)
    {
      cuts[i].size = l;
      cuts[i].length = long(double(l)*dutycycle);
      cuts[i].amp = Math::randomfloat(minamp,maxamp);
      cuts[i].cents = Math::randomfloat(mindetune,maxdetune);
      if(semi)
        cuts[i].pan = Math::randomfloat(minpan,maxpan);
    }
  }
}

void BeatAccentCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                                  long unitsdone, long totalunits, long subdiv, double spu)
{
  const long unitsleft = totalunits - unitsdone;
  const long unitInBar = unitsdone % subdiv;
  const long beat = unitInBar * 4 / subdiv;
  const bool accentedBeat = (beat == 0 || beat == 2);
  const float probability = accentedBeat ? accentStrength : syncopation;
  const bool split = Math::randomfloat(0.f, 1.f) < probability;
  const long nextBeatUnit = ((beat + 1) * subdiv + 3) / 4;
  unitsinblock = std::min(nextBeatUnit - unitInBar, unitsleft);

  long first = unitsinblock;
  if (split && unitsinblock > 1)
    first = std::max(1L, unitsinblock / 2);
  const long second = unitsinblock - first;
  cuts.resize(second > 0 ? 2 : 1);

  cuts[0].size = long(first * spu);
  cuts[0].length = long(cuts[0].size * dutycycle);
  cuts[0].amp = Math::randomfloat(minamp, maxamp) * (accentedBeat ? 1.f : ghostGain);
  SetRole(cuts[0], !accentedBeat);
  if (second > 0)
  {
    cuts[1].size = long(second * spu);
    cuts[1].length = long(cuts[1].size * dutycycle);
    cuts[1].amp = Math::randomfloat(minamp, maxamp) * ghostGain;
    SetRole(cuts[1], true);
  }
}

void MotifVariationCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                                      long unitsdone, long totalunits, long subdiv, double spu)
{
  const long unitInBar = unitsdone % subdiv;
  const long beat = unitInBar * 4 / subdiv;
  const long nextBeatUnit = ((beat + 1) * subdiv + 3) / 4;
  unitsinblock = std::min(nextBeatUnit - unitInBar, totalunits - unitsdone);

  const long totalBeat = AbsoluteUnits(unitsdone, totalunits) * 4 / subdiv; // runs on across phrases
  const long cycle = totalBeat / motifLength;
  const long group = cycle / repeatCount;
  if (motif.size() != static_cast<size_t>(motifLength))
  {
    motif.resize(motifLength);
    for (auto &&split : motif)
      split = Math::randomfloat(0.f, 1.f) < 0.5f;
    activeMotif = motif;
    activeGroup = 0;
  }
  if (group != activeGroup)
  {
    activeMotif = motif;
    for (auto &&split : activeMotif)
      if (Math::randomfloat(0.f, 1.f) < variationAmount)
        split = !split;
    activeGroup = group;
  }

  const bool mutated = activeMotif[totalBeat % motifLength] != motif[totalBeat % motifLength];
  const bool split = activeMotif[totalBeat % motifLength] && unitsinblock > 1;
  const long first = split ? std::max(1L, unitsinblock / 2) : unitsinblock;
  const long second = unitsinblock - first;
  cuts.resize(second > 0 ? 2 : 1);
  cuts[0].size = long(first * spu);
  cuts[0].length = long(cuts[0].size * dutycycle);
  cuts[0].amp = Math::randomfloat(minamp, maxamp);
  SetRole(cuts[0], mutated);
  if (second > 0)
  {
    cuts[1].size = long(second * spu);
    cuts[1].length = long(cuts[1].size * dutycycle);
    cuts[1].amp = Math::randomfloat(minamp, maxamp);
    SetRole(cuts[1], true);
  }
}

void CallResponseCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                                     long unitsdone, long totalunits, long subdiv, double spu)
{
  const long unitInBar = unitsdone % subdiv;
  const long beat = unitInBar * 4 / subdiv;
  const long nextBeatUnit = ((beat + 1) * subdiv + 3) / 4;
  unitsinblock = std::min(nextBeatUnit - unitInBar, totalunits - unitsdone);

  // position counted over all phrases, so call and response alternate even with one-bar phrases
  const long absolute = AbsoluteUnits(unitsdone, totalunits);
  if (callPattern.size() != static_cast<size_t>(patternLength))
  {
    callPattern.resize(patternLength);
    responseRoll.resize(patternLength);
    for (size_t i = 0; i < callPattern.size(); ++i)
    {
      callPattern[i] = Math::randomfloat(0.f, 1.f) < 0.5f;
      responseRoll[i] = Math::randomfloat(0.f, 1.f);
    }
  }

  const long bar = absolute / subdiv;
  const bool response = (bar / alternateEvery) % 2 != 0;
  const size_t step = size_t((absolute * 4 / subdiv) % patternLength);
  const bool changed = responseRoll[step] < responseChange;
  const bool split = (response && changed ? !callPattern[step] : callPattern[step])
      && unitsinblock > 1;
  const long first = split ? std::max(1L, unitsinblock / 2) : unitsinblock;
  const long second = unitsinblock - first;
  cuts.resize(second > 0 ? 2 : 1);
  cuts[0].size = long(first * spu);
  cuts[0].length = long(cuts[0].size * dutycycle);
  cuts[0].amp = Math::randomfloat(minamp, maxamp);
  SetRole(cuts[0], response);
  if (second > 0)
  {
    cuts[1].size = long(second * spu);
    cuts[1].length = long(cuts[1].size * dutycycle);
    cuts[1].amp = Math::randomfloat(minamp, maxamp);
    SetRole(cuts[1], true);
  }
}

void EuclidCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                               long unitsdone, long totalunits, long subdiv, double spu)
{
  const long steps = subdiv;
  const long h = std::min(hits, steps);
  const long rot = rotation % steps;
  const long unitInBar = unitsdone % steps;
  const long remaining = std::min(steps - unitInBar, totalunits - unitsdone);
  unitsinblock = remaining; // the block is the rest of the bar; each hit starts a new cut
  long bounds[66];
  long n = 0;
  bounds[n++] = 0;
  for (long k = 1; k < remaining; ++k)
  {
    const long shifted = (unitInBar + k - rot + steps) % steps;
    if ((shifted * h) % steps < h) // evenly spread hits, e.g. 3 of 8 -> x..x..x.
      bounds[n++] = k;
  }
  bounds[n] = remaining;
  cuts.resize(n);
  for (long i = 0; i < n; ++i)
  {
    cuts[i].size = long((bounds[i + 1] - bounds[i]) * spu);
    cuts[i].length = long(cuts[i].size * dutycycle);
    cuts[i].amp = Math::randomfloat(minamp, maxamp);
    SetRole(cuts[i], i > 0); // the first cut is live input, the others retrigger the start of the bar
  }
}

void ScatterCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                                long unitsdone, long totalunits, long subdiv, double spu)
{
  const long remaining = std::min(subdiv - unitsdone % subdiv, totalunits - unitsdone); // the rest of the bar
  unitsinblock = remaining;
  const long slice = std::min(remaining, std::max(1L, long(std::lround(subdiv / double(4L << (grain - 1))))));
  cuts.clear();
  for (long u = 0; u < remaining; u += slice)
  {
    CutInfo cut;
    const long units = std::min(slice, remaining - u);
    cut.size = long(units * spu);
    cut.length = long(cut.size * dutycycle);
    cut.amp = Math::randomfloat(minamp, maxamp);
    SetRole(cut, u > 0);
    if (u > 0) // only what was recorded before this cut starts can be replayed
    {
      const double needed = double(cut.length) * std::pow(2.0, cut.cents / 1200.0) + 2.0;
      const long maxk = std::max(0L, long(std::floor((u * spu - needed) / spu)));
      const long k = std::min(maxk, long(Math::randomfloat(0.f, 1.f) * spread * float(maxk + 1)));
      cut.offset = long(k * spu);
    }
    cuts.push_back(cut);
  }
}

void FreezeCutProc::ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                               long unitsdone, long totalunits, long subdiv, double spu)
{
  const long wanted = std::max(1L, std::lround(hold * subdiv / 4.0));
  unitsinblock = std::min(wanted, totalunits - unitsdone);
  const double block = double(unitsinblock) * spu;
  double remaining = block;
  double size = block / 4.0; // the caught slice; the repeats follow it until the block is full
  const double smallest = block / 64.0;
  cuts.clear();
  for (int i = 0; remaining >= 1.0 && i < 48; ++i)
  {
    CutInfo cut;
    cut.size = long(std::min(size, remaining));
    cut.length = long(double(cut.size) * dutycycle);
    cut.amp = Math::randomfloat(minamp, maxamp) * std::pow(gain, float(i));
    cuts.push_back(cut);
    remaining -= double(cut.size);
    size = std::max(size * shrink, smallest);
  }
  const size_t n = cuts.size();
  for (size_t i = 0; i < n; ++i)
  {
    const float phase = n > 1 ? float(i) / float(n - 1) : 0.f; // pan and pitch glide over the repeats
    cuts[i].pan = minpan + (maxpan - minpan) * phase;
    cuts[i].cents = mindetune + (maxdetune - mindetune) * phase;
  }
}

//-------------------------------------------------------------------------------

ListenerManager::ListenerManager()	{}

void ListenerManager::OnPhrase(long bar, long sd)
{
  for(int i=0;i<listeners.size();++i) {
    listeners[i]->OnPhrase(bar,sd);
  }
}

void ListenerManager::OnBlock(long bar, long sd)
{
  for(int i=0;i<listeners.size();++i)
  {
    listeners[i]->OnBlock(bar,sd);
  }
}

void ListenerManager::OnUnit(long bar, long sd)
{
  for(int i=0;i<listeners.size();++i)
  {
    listeners[i]->OnUnit(bar,sd);
  }
}

void ListenerManager::OnCut(long cut, long numcuts)
{
  for(int i=0;i<listeners.size();++i)
  {
    listeners[i]->OnCut(cut,numcuts);
  }
}

void ListenerManager::RegisterListener(BBCutListener *l)
{
  if(l)
    listeners.push_back(l);
}

//------------------------------------------------------------------------
LivePlayer::LivePlayer()
: currentcut(0)
, inputindex(0)
, readindex(0)
, ll(0.f)
, lr(0.f)
, rl(0.f)
, rr(0.f)
, fade(1)
, buffersize(0)
, ratio(1.0)
, listenermanager(NULL)
{
  cuts.reserve(kMaxCuts);
  SetMaxLength(8*44100);
}

void LivePlayer::SetMaxLength(long samples)
{
  inputbufferL.assign(samples,0.f);
  inputbufferR.assign(samples,0.f);
  cuts.clear();
  currentcut = 0;
}

void LivePlayer::SetListenerManager(ListenerManager *lm)
{
  listenermanager = lm;
}

void LivePlayer::SetFade(float v)
{
  if(v<1.f) v = 1.f ; //0.1f;
  fade = v;
}

void LivePlayer::OnBlock(const std::vector<CutInfo> &newcuts)
{
  if(!newcuts.empty())
  {
    cuts = newcuts;
    //rotation matrix
    // [ll lr]
    // [rl rr]
    const float pan = cuts[0].pan;
    const float amp = cuts[0].amp;
    ll = amp * ((pan<0)? 1.f :  cos(pan*2*pi_4));
    lr = amp * ((pan<0)? 0.f :  sin(pan*2*pi_4));
    rl = amp * ((pan>0)? 0.f : -sin(pan*2*pi_4));
    rr = amp * ((pan>0)? 1.f :  cos(pan*2*pi_4));
    inputindex = readindex = 0;
    currentcut=0;
    
    // tell cut-synchrone effects
    if(listenermanager)
      listenermanager->OnCut(currentcut,cuts.size()); // allow interpolation...
    
    
    // shortcut: cuts longer than the buffer (8 s) are shortened; enlarge for bars slower than 30 bpm in 4/4
    const long capacity = long(inputbufferL.size());
    buffersize = 0;
    for(CutInfo &cut : cuts)
    {
      cut.size = std::min(cut.size, capacity);
      cut.length = std::min(cut.length, capacity);
      buffersize = std::max(buffersize, cut.size);
      if(cut.offset > 0) // scattered replay: the recording has to reach the end of the replayed part
      {
        const long span = long(cut.length*pow(2.0,cut.cents/1200.0)) + 2;
        cut.offset = std::max(0L, std::min(cut.offset, capacity - span));
        buffersize = std::max(buffersize, std::min(capacity, cut.offset + span));
      }
    }
    std::fill_n(inputbufferL.begin(), buffersize, 0.f);
    std::fill_n(inputbufferR.begin(), buffersize, 0.f);
    ratio = 1.0; // the first cut records the input, so it is never pitched
    reversing = false;
    for(size_t i=1;i<cuts.size();i++)
      cuts[i].reverse = Math::randomfloat(0.0,1.0) < reversechance;
  }
}

//------------------------------------------------------------------------------------------------
#include <algorithm>
#include <functional>
#include <cassert>
using std::for_each;

BBCutter::BBCutter(LivePlayer &player)
: player(player)
, tempo(180)
, sr(44100)
, subdiv(8)
, numerator(4)
, denominator(4)
, beatsPerBar(4.0*numerator/double(denominator))
//states
, unitsdone(0)
, totalunits(0)
, barsnow(0)
, unitsinblock(0)
, unitsinsideblock(0)
, barsinsample(1)
, slicestart(0)
, strategy(&cutproc11)
{
  cuts.reserve(kMaxCuts);
  procs.reserve(kNumCutProcs);
  procs.push_back(&cutproc11);
  procs.push_back(&warpcutproc);
  procs.push_back(&sqpusher);
  procs.push_back(&beatAccent);
  procs.push_back(&motifVariation);
  procs.push_back(&callResponse);
  procs.push_back(&euclid);
  procs.push_back(&freeze);
  procs.push_back(&scatter);
  
  player.SetListenerManager(&listenermanager);
}

 BBCutter::~BBCutter()
{
}

void BBCutter::RegisterListener(BBCutListener *l)
{
  listenermanager.RegisterListener(l);
}

void	BBCutter::SetCutProc(long i)
{
  assert(i>=0 && i<procs.size());
  if(i>=0 && i<procs.size())
  {
    strategy = procs[i];
  }
}

void	BBCutter::SetBarsInSample(long bars) { barsinsample = bars; UpdateRates(); }
void	BBCutter::SetTempo(double v) { tempo=v; UpdateRates(); }
void	BBCutter::SetSubdiv(long v)
{
  if(v != subdiv) // the running phrase is sized for the old grid
    Reset();
  subdiv = v;
  UpdateRates();
}
void	BBCutter::SetStutterChance(float chance)  { cutproc11.SetStutterChance(chance);}
void	BBCutter::SetStutterArea(float area)      { cutproc11.SetStutterArea(area);}
void	BBCutter::SetMaxRepeats(long repeats)     { cutproc11.SetMaxRepeats(repeats);}
void	BBCutter::SetMinRepeats(long repeats)     { cutproc11.SetMinRepeats(repeats);}
void	BBCutter::SetStraightChance(float chance) { warpcutproc.SetStraightChance(chance);}
void	BBCutter::SetRegularChance(float chance)  { warpcutproc.SetRegularChance(chance);}
void	BBCutter::SetRitardChance(float chance)   { warpcutproc.SetRitardChance(chance);}
void	BBCutter::SetAccel(float v)               { warpcutproc.SetAccel(v);}
void	BBCutter::SetActivity(float v)            { sqpusher.SetActivity(v);}
void BBCutter::SetAccentStrength(float v)       { beatAccent.SetAccentStrength(v);}
void BBCutter::SetSyncopation(float v)          { beatAccent.SetSyncopation(v);}
void BBCutter::SetAccentDepth(float v)          { beatAccent.SetDepth(v);}
void BBCutter::SetReverseChance(float v)        { player.SetReverseChance(v);}
void BBCutter::SetEuclidHits(long v)            { euclid.SetHits(v);}
void BBCutter::SetEuclidRotation(long v)        { euclid.SetRotation(v);}
void BBCutter::SetFreezeHold(long v)            { freeze.SetHold(v);}
void BBCutter::SetFreezeDecay(float v)          { freeze.SetDecay(v);}
void BBCutter::SetFreezeShorten(float v)        { freeze.SetShorten(v);}
void BBCutter::SetScatterSpread(float v)        { scatter.SetSpread(v);}
void BBCutter::SetScatterGrain(long v)          { scatter.SetGrain(v);}
void BBCutter::SetMotifLength(long v)            { motifVariation.SetMotifLength(v);}
void BBCutter::SetVariationAmount(float v)       { motifVariation.SetVariationAmount(v);}
void BBCutter::SetRepeatCount(long v)            { motifVariation.SetRepeatCount(v);}
void BBCutter::SetPatternLength(long v)           { callResponse.SetPatternLength(v);}
void BBCutter::SetResponseChange(float v)         { callResponse.SetResponseChange(v);}
void BBCutter::SetAlternateEvery(long v)          { callResponse.SetAlternateEvery(v);}
void	BBCutter::SetFade(float v)                { player.SetFade( ms2samples(v,sr) );}
void	BBCutter::SetMinPhraseLength(long v) { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMinPhraseLength(v);});}
void	BBCutter::SetMaxPhraseLength(long v) { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMaxPhraseLength(v);});}
void	BBCutter::SetMinAmp(float v)      { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMinAmp(v);});}
void	BBCutter::SetMaxAmp(float v)      { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMaxAmp(v);});}
void	BBCutter::SetMinPan(float v)      { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMinPan(v);});}
void	BBCutter::SetMaxPan(float v)      { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMaxPan(v);});}
void	BBCutter::SetDutyCycle(float v)   { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetDutyCycle(v);});}
void	BBCutter::SetFillDutyCycle(float v) { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetFillDutyCycle(v);});}
void	BBCutter::SetMinDetune(float v)   { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMinDetune(v);});}
void	BBCutter::SetMaxDetune(float v)   { for_each(procs.begin(),procs.end(),[&] (auto& proc) {proc->SetMaxDetune(v);});}
void	BBCutter::SetNumerator(double v)  { numerator   = v; beatsPerBar=4.0*numerator/denominator; UpdateRates();}
void	BBCutter::SetDenominator(double v) { denominator = v; beatsPerBar=4.0*numerator/denominator; UpdateRates();}

void	BBCutter::SetSampleRate(double v)
{
  sr = v;
  UpdateRates();
}

void	BBCutter::SetTimeInfos(double bpm,double num,double den,double srate)
{
  bool changed = false;
  if(tempo != bpm)
  {
    tempo = bpm;
    changed = true;
  }
  if(numerator != num)
  {
    numerator = num;
    changed = true;
  }
  if(denominator != den)
  {
    denominator = den;
    changed = true;
  }
  if(srate != sr)
  {
    sr = srate;
    changed = true;
  }
  if(changed)
  {
    beatsPerBar=4.0*numerator/denominator;
    UpdateRates();
  }
}

void	BBCutter::UpdateRates()
{
}

void	BBCutter::Phrase(long bar, long sd)
{
  barsnow = strategy->ChoosePhraseLength();
  totalunits = barsnow*subdiv;
  unitsdone = 0;
  
  listenermanager.OnPhrase(bar,sd);
}

void	BBCutter::Block(long bar,long sd)
{
  unitsinsideblock=0;
  cuts.clear(); // keeps the reserved memory, and resize() then gives fresh CutInfos
  strategy->ChooseCuts(cuts,unitsinblock,
                       unitsdone,totalunits,subdiv,SamplesPerUnit());
  player.OnBlock(cuts);
  
  listenermanager.OnBlock(bar,sd);
}

void	BBCutter::Unit(long bar, long sd)
{
  if( totalunits<=0 ) // fresh or reset: phrase right away, wherever we are in the bar
    Phrase(bar,sd);
  else if( unitsdone>=totalunits || unitsdone<0 ) //out of phrase bounds and start of a bar
  {
    if(sd == 0)
      Phrase(bar,sd);
    else
      return;
  }
  
  if( unitsinsideblock>=unitsinblock || unitsinsideblock<0) //out of block bounds
    Block(bar,sd);
  
  unitsinsideblock++;
  unitsdone++;
  
  listenermanager.OnUnit(bar,sd);
}

void	BBCutter::Reset()
{
  totalunits = unitsdone = unitsinblock = unitsinsideblock = 0;
  for(CutProc *proc : procs) proc->ResetPosition();
}

void	BBCutter::SetPosition(long bar, long sd)
{
  const long delta = sd - (unitsdone % subdiv); // a bar is subdiv steps, as in Kernel::process
  unitsinsideblock += delta;
  unitsdone += delta;
  Unit(bar,sd);
}

