/*
 This file is part of Livecut
 Copyright 2004 by Remy Muller.
 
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

#ifndef BBCUTTER_H
#define BBCUTTER_H

#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <numeric>

//-------------------------------------------------------------------------------
struct Math
{
	static inline long  randominteger(long min, long max)
	{
    return long(0.5000001+randomfloat(min,max));
  }
	
	static inline double randomfloat(double min , double max)
	{
    return min + (max-min)*double(rand())/double(RAND_MAX);
  }
  
  static inline void randomseed(unsigned int seed)
  {
    srand(seed);
  }
  
  template<class T>
  static inline T wchoose(T *values,double *weights,long size)
  {
    const double v = randomfloat(0.0,std::accumulate(weights,weights+size,0.0));
    double sum = 0.0;
    long index;
    for(index=0;index<size-1;++index)
      if(v<(sum+=weights[index]))
        break;
    return values[index];
  }
	
  static inline float clip(const float x,const float mn,const float mx)
  {
    return std::min(std::max(x,mn),mx);
  }
};

static const float pi_4 = atan(1.f);

// more than the largest block of cuts: a stutter has under 8 cuts per step of one bar
static const int kMaxCuts = 512;

struct CutInfo
{
	long size;
	long length; //<= size
	float pan;
	float amp;
	float cents;
	long offset {0};      // start of the replay inside the recorded block (samples); 0 = its beginning
	bool reverse {false}; // play this cut backwards (never the first, which is live)
	// bit crusher
	float bits;
	float sr;
	CutInfo();
};

enum CutId
{
  kCutProc11=0,
  kWarpCut,
  kSQPusher,
  kBeatAccent,
  kMotifVariation,
  kCallResponse,
  kEuclid,
  kFreeze,
  kScatter,
  kAll,
  kNumCutProcs
};

/**
 @brief base class for cut procedures
 */
class CutProc
{
public:
	CutProc();
  virtual ~CutProc();
  
	void SetMinAmp(float v);
	void SetMaxAmp(float v);
	void SetMinPan(float v);
	void SetMaxPan(float v);
	void SetMinDetune(float v);
	void SetMaxDetune(float v);
	void SetDutyCycle(float v);
	void SetFillDutyCycle(float v);
  void SetMinPhraseLength(long v);
  void SetMaxPhraseLength(long v);
  
  // forget the position when playback restarts or the grid changes
  virtual void ResetPosition() { unitsBefore = lastTotal = 0; started = false; }
  virtual long ChoosePhraseLength();
  virtual void ChooseCuts(std::vector<CutInfo> &cuts,
                          long &unitsinblock,
                          long unitsdone,
                          long totalunits,
                          long subdiv,
                          double spu);
  
protected:
  // units since the first phrase, so patterns can run on across phrase boundaries
  long AbsoluteUnits(long unitsdone, long totalunits)
  {
    if(unitsdone==0)
    {
      if(started) unitsBefore += lastTotal;
      started = true;
    }
    lastTotal = totalunits;
    return unitsBefore + unitsdone;
  }
  long unitsBefore {0}, lastTotal {0};
  bool started {false};
  // plain cuts get the Min pan/pitch, "special" ones (second half, mutated, response) get the Max
  void SetRole(CutInfo &c, bool special) const { c.pan = special ? maxpan : minpan; c.cents = special ? maxdetune : mindetune; }
  float minamp,maxamp,minpan,maxpan,mindetune,maxdetune,dutycycle,filldutycycle;
  long maxphraselength,minphraselength;
};

//-------------------------------------------------------------------------------
class CutProc11 : public CutProc
{
public:
	CutProc11();
  
	void SetStutterChance(float v);
	void SetStutterArea(float v);
	void SetMinRepeats(long v);
	void SetMaxRepeats(long v);
  
	void ChooseCuts(std::vector<CutInfo> &cuts,
                  long &unitsinblock,
                  long unitsdone,
                  long totalunits,
                  long subdiv,
                  double spu);

private:
  long ChooseRepeats();
	long ChooseUnitsInCut(long subdiv);
  
private:
	float stutterchance,stutterarea;
	long minrepeats, maxrepeats;
};

//-------------------------------------------------------------------------------
class WarpCutProc : public CutProc
{
public:
	WarpCutProc();
  
	void SetStraightChance(float chance);
	void SetRegularChance(float chance);
	void SetRitardChance(float chance);
	void SetAccel(float v);
  
	void ChooseCuts(std::vector<CutInfo> &cuts,
                  long &unitsinblock,
                  long unitsdone,
                  long totalunits,
                  long subdiv,
                  double spu);
  
	long ChooseRepeats(float beatsinblock);
	long ChooseBlockSize();
  
private:
	float straightchance, regularchance, ritardchance, accel;
};

//-------------------------------------------------------------------------------
class SQPusherCutProc : public CutProc
{
public:
  SQPusherCutProc();
  void SetActivity(float v);
  
  
  long ChoosePhraseLength();
	void ChooseCuts(std::vector<CutInfo> &cuts,
                  long &unitsinblock,
                  long unitsdone,
                  long totalunits,
                  long subdiv,
                  double spu);

private:
  void sqpusherinit();

private:
  typedef std::vector< std::vector< std::vector<double> > > CutSequence;
  double activity;
  bool fill;
  long fillnumber,fillpos,fillunits {0};
  double fillbeats {0.0};
  CutSequence cs;
};

class BeatAccentCutProc : public CutProc
{
public:
  BeatAccentCutProc() : accentStrength(0.7f), syncopation(0.2f) {}
  void SetAccentStrength(float v) { accentStrength = v; }
  void SetSyncopation(float v) { syncopation = v; }
  void SetDepth(float v) { ghostGain = std::pow(10.f, -v * 18.f / 20.f); } // 0..100% = 0..-18 dB
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  float accentStrength, syncopation, ghostGain {0.355f}; // -9 dB
};

class MotifVariationCutProc : public CutProc
{
public:
  MotifVariationCutProc() : motifLength(4), repeatCount(2), variationAmount(0.25f) { motif.reserve(8); activeMotif.reserve(8); }
  void SetMotifLength(long v) { motifLength = std::max(1L, std::min(v, 8L)); }
  void SetVariationAmount(float v) { variationAmount = v; }
  void SetRepeatCount(long v) { repeatCount = std::max(1L, std::min(v, 8L)); }
  void ResetPosition() override { CutProc::ResetPosition(); activeMotif = motif; activeGroup = 0; }
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  long motifLength, repeatCount, activeGroup {-1};
  float variationAmount;
  std::vector<bool> motif, activeMotif;
};

class CallResponseCutProc : public CutProc
{
public:
  CallResponseCutProc() : patternLength(4), alternateEvery(1), responseChange(0.5f) { callPattern.reserve(8); responseRoll.reserve(8); }
  void SetPatternLength(long v) { patternLength = std::max(1L, std::min(v, 8L)); }
  void SetResponseChange(float v) { responseChange = v; }
  void SetAlternateEvery(long v) { alternateEvery = std::max(1L, std::min(v, 8L)); }
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  long patternLength, alternateEvery;
  float responseChange;
  std::vector<bool> callPattern;
  std::vector<float> responseRoll; // per beat; the Change slider compares against it, so it acts live
};

// hits spread as evenly as possible over the steps of a bar; each hit restarts the recorded start of the bar
class EuclidCutProc : public CutProc
{
public:
  void SetHits(long v) { hits = std::max(1L, std::min(v, 16L)); }
  void SetRotation(long v) { rotation = std::max(0L, std::min(v, 15L)); }
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  long hits {5}, rotation {0};
};

// catches the start of a block and repeats it, every repeat quieter (decay) and optionally shorter
class FreezeCutProc : public CutProc
{
public:
  void SetHold(long v) { hold = std::max(1L, std::min(v, 4L)); }
  void SetDecay(float v) { gain = std::pow(10.f, -v * 12.f / 20.f); } // 0..100% = 0..-12 dB per repeat
  void SetShorten(float v) { shrink = 1.f - 0.4f * v; }               // each repeat is this much shorter
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  long hold {2}; // beats
  float gain {0.5f}, shrink {0.88f};
};

// the first slice is live input; every other slice replays a random, already recorded part of the bar
class ScatterCutProc : public CutProc
{
public:
  void SetSpread(float v) { spread = v; }                          // 0 = always the start of the bar, 1 = anywhere recorded
  void SetGrain(long v) { grain = std::max(1L, std::min(v, 4L)); } // slice = 1 beat, 1/2, 1/4, 1/8 beat
  void ChooseCuts(std::vector<CutInfo> &cuts, long &unitsinblock,
                  long unitsdone, long totalunits, long subdiv, double spu);
private:
  float spread {0.5f};
  long grain {2};
};

//-------------------------------------------------------------------------------
/*
 the BBCutter has to notify about phrase, blocks and units
 the player has to notify about cuts
 */
class BBCutListener
{
public:
	BBCutListener() { }
	virtual ~BBCutListener() { }
	virtual void OnPhrase(long bar, long sd) { }
	virtual void OnBlock(long bar, long sd) { }
	virtual void OnUnit(long bar, long sd) { }
	virtual void OnCut(long cut, long numcuts) { }
};

class ListenerManager
{
	std::vector<BBCutListener*> listeners;
public:
	ListenerManager();
	
  void OnPhrase(long bar, long sd);
	void OnBlock(long bar, long sd);
  void OnUnit(long bar, long sd);
  void OnCut(long cut, long numcuts);
	
  void RegisterListener(BBCutListener *l);
};

static float trapeze(long i,long fade, long size)
{
  const long fadein  = (i<fade);
  const long fadeout = (i>=(size-fade));
  const float env = fadein                * (i)
  + (1-fadein)*(1-fadeout)* (fade)
  +  fadeout              * (fade-i);
  return float(env)/float(fade);
}

static float expenv(float i,float fade,float size)
{
  return (1-exp(-5*i/fade)) * (1-exp(5*(i-size)/fade));
}

class LivePlayer
{
public:
	LivePlayer();
	void SetListenerManager(ListenerManager *lm);
  void SetFade(float v);
  void OnBlock(const std::vector<CutInfo> &newcuts);
  void SetMaxLength(long samples); // allocates: not for the audio thread
  void SetReverseChance(float v) { reversechance = v; }

  inline bool tick(float &outL, float &outR,const float inL,const float inR)
  {
    if(currentcut<cuts.size())
    {
      if(inputindex<buffersize) //store input
      {
        inputbufferL[inputindex] = inL;
        inputbufferR[inputindex] = inR;
        inputindex++;
      }
      
      if(readindex<cuts[currentcut].length) //dutycycle on
      {
        double readpos = readindex*ratio;
        if(reversing) readpos = std::max(0.0, cuts[currentcut].length*ratio - readpos - 1.0); // replay the recorded slice backwards
        readpos += cuts[currentcut].offset;
        const long pos = long(readpos);
        const float frac = float(readpos-pos);
        const float l = sample(inputbufferL,pos)*(1-frac)+sample(inputbufferL,pos+1)*frac;
        const float r = sample(inputbufferR,pos)*(1-frac)+sample(inputbufferR,pos+1)*frac;
        //rotation matrix
        const float env = expenv(readindex,fade,cuts[currentcut].length);
        
        outL = env*(ll*l + rl*r);
        outR = env*(lr*l + rr*r);
        readindex++;
      }
      else                             //dutycycle off
      {
        readindex++;
        outL = 0.f;
        outR = 0.f;
      }
      
      if(readindex>=cuts[currentcut].size) //end of cut
      {
        currentcut++;
        readindex = 0;
        if(currentcut>=cuts.size())
        {
          outL = 0.f;
          outR = 0.f;
          return false;
        }
				const float amp = cuts[currentcut].amp;
				const float pan = cuts[currentcut].pan;
        ll = amp * ((pan<0)? 1.f :  cos(pan*2*pi_4));
        lr = amp * ((pan<0)? 0.f :  sin(pan*2*pi_4));
        rl = amp * ((pan>0)? 0.f : -sin(pan*2*pi_4));
        rr = amp * ((pan>0)? 1.f :  cos(pan*2*pi_4));
        
        ratio = pow(2.0,cuts[currentcut].cents/1200.0);
        reversing = cuts[currentcut].reverse;
        // tell cut-synchrone effects
        if(listenermanager)
          listenermanager->OnCut(currentcut,cuts.size()); // allow interpolation...
        
        return true;
      }
    }
    else
    {
      outL = 0.f;
      outR = 0.f;
    }
    
		return false;
  }
  
private:
  inline float sample(const std::vector<float> &buffer, long pos) const
  {
    return pos<buffersize ? buffer[pos] : 0.f;
  }
  
	std::vector<float> inputbufferL;
	std::vector<float> inputbufferR;
  long buffersize; // part of the buffers used by the current block
  double ratio;    // playback speed of the current cut
  long currentcut;
  long inputindex,readindex;
  float ll,lr,rl,rr;
  long fade;
  float reversechance {0.f};
  bool reversing {false};
  std::vector<CutInfo> cuts;
	ListenerManager *listenermanager;
};

//------------------------------------------------------------------------------------------------
inline float ms2samples(float t,float sr)
{
  return (t*0.001f)*sr;
}

class BBCutter
{
public:
	BBCutter(LivePlayer &player);
  ~BBCutter();
  
	void RegisterListener(BBCutListener *l);
	void	SetCutProc(long i);
	
  void	SetBarsInSample(long bars) ;
	void	SetTempo(double v) ;
	void	SetSubdiv(long v) ;
	void	SetStutterChance(float chance);
	void	SetStutterArea(float area);
  void	SetMaxRepeats(long repeats);
	void	SetMinRepeats(long repeats);
	void	SetStraightChance(float chance);
	void	SetRegularChance(float chance);
	void	SetRitardChance(float chance);
	void	SetAccel(float v);
  void	SetActivity(float v);
  void SetAccentStrength(float v);
  void SetSyncopation(float v);
  void SetAccentDepth(float v);
  void SetEuclidHits(long v);
  void SetEuclidRotation(long v);
  void SetFreezeHold(long v);
  void SetFreezeDecay(float v);
  void SetFreezeShorten(float v);
  void SetScatterSpread(float v);
  void SetScatterGrain(long v);
  void SetReverseChance(float v);
  void SetMotifLength(long v);
  void SetVariationAmount(float v);
  void SetRepeatCount(long v);
  void SetPatternLength(long v);
  void SetResponseChange(float v);
  void SetAlternateEvery(long v);
  void	SetFade(float v);
  void	SetMinPhraseLength(long v);
	void	SetMaxPhraseLength(long v);
	void	SetMinAmp(float v);
	void	SetMaxAmp(float v);
	void	SetMinPan(float v);
	void	SetMaxPan(float v);
	void	SetDutyCycle(float v);
	void	SetFillDutyCycle(float v);
	void	SetMinDetune(float v);
	void	SetMaxDetune(float v);
	void	SetNumerator(double v);
	void	SetDenominator(double v);
	
  void	SetSampleRate(double v);
	void	SetTimeInfos(double bpm,double num,double den,double srate);
	void	UpdateRates();
  
	inline long	  GetUnitPosition() { return slicestart+unitsinsideblock;}
	inline double BeatsPerSecond(double tempo) { return tempo/60.0;}
	inline double SamplesPerBeat(double sr,double tempo) { return sr/BeatsPerSecond(tempo);}
	inline double SamplesPerBar() { return SamplesPerBeat(sr,tempo)*beatsPerBar;}
	inline double SamplesPerUnit() { return SamplesPerBar()/double(subdiv);}
  
	void	Phrase(long bar, long sd);
  void	Block(long bar,long sd);
  void	Unit(long bar, long sd);
	void	SetPosition(long bar, long sd);
	void	Reset(); // forget the running phrase: the next unit starts a new one
  
private:
	// params
	double	tempo, sr;
	long	subdiv;
	double	numerator,denominator,beatsPerBar;
  
	// states
	long	unitsdone, totalunits, barsnow,
  unitsinblock, unitsinsideblock,	barsinsample,slicestart;
  
	CutProc11 cutproc11;
	WarpCutProc warpcutproc;
	SQPusherCutProc sqpusher;
	BeatAccentCutProc beatAccent;
	MotifVariationCutProc motifVariation;
	CallResponseCutProc callResponse;
	EuclidCutProc euclid;
	FreezeCutProc freeze;
	ScatterCutProc scatter;
	CutProc	*strategy;
  std::vector<CutProc *> procs;
	ListenerManager listenermanager;
	LivePlayer	&player;
  std::vector<CutInfo> cuts;
};

#endif

