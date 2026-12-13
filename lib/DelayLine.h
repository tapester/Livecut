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

#if !defined(_mDelay_line__)
#define _mDelay_line__

#include <cmath>

//-------------------------------------------------------
inline float linear_interpolation(const float* data, unsigned long mask, float pos)
{
	int ipos = static_cast<int>(std::floor(pos));
	float frac = pos-ipos;
  return (1.0f-frac)*data[ipos&mask] + frac*data[(ipos+1)&mask];
}

//-------------------------------------------------------
class DelayLine
{
public:
  DelayLine(float delay=22050, long size=44100);
  ~DelayLine();

  void set_delay(float delay);

  inline float tick(const float x)
	{
		mpBuffer[mWriteIndex] = x;
		const float pos = float(mWriteIndex+mSize)-mDelay;
		(++mWriteIndex) &= mMask;
		return (mLastOut = linear_interpolation(mpBuffer,mMask,pos));
	}

  void clear();

  inline float lastOut()  {return mLastOut;}

private:
  float* mpBuffer;
  float mLastOut;
  float mDelay;
  long mWriteIndex;
  long mMask;
  long mSize;
};

#endif //_mDelay_line_
