// The pictures between two of the game's frames, for 60 pictures a second (F1, Settings, Graphics, Frame rate). The
// game makes 30 frames a second, and everything in a match is timed by them, so it goes on making 30. For 60, the window
// draws each frame's display list twice: first with every 3D thing halfway between where the frame before drew it and
// where this frame draws it, then as the game made it. Only the matrices differ: Fast3D takes other matrices in place
// of the list's (the second argument of Interpreter::Run). C++ only.
#ifndef TD_FRAME_BLEND_H
#define TD_FRAME_BLEND_H

#include <cstdint>
#include <memory>
#include <unordered_map>

#include "fast/interpreter.h"
#include "frame_scene.h"

namespace td {

using Matrices = std::unordered_map<Mtx*, MtxF>;

// Whether the picture jumps from one camera to the other, as when the game cuts to another view: the camera turned by
// more than it ever turns in one frame, or moved further. A picture halfway between two views shows neither.
bool IsCameraCut(const float before[4][4], const float now[4][4]);

// Keeps the frame before, and blends it with the frame now.
class FrameBlender {
  public:
    FrameBlender();
    ~FrameBlender();

    // The scene to fill with the game's next frame; call Next once it is filled. Forget drops the frames kept, when the
    // game drew something else or nothing at all in between.
    FrameScene& Scene();
    void Next();
    void Forget();

    // The matrices that put each 3D thing `part` of the way (0 to 1) from the frame before to the frame now: it goes
    // straight from place to place and turns the shorter way round, on what it hangs from (a wrestler's parts on the
    // body). Empty when nothing can be blended: there is no frame before, or the camera cut. What was not there in the
    // frame before, or jumped to another place or pose, is left out, and so is drawn as the frame now has it.
    Matrices Blend(float part) const;

  private:
    std::unique_ptr<FrameScene> mNow, mBefore, mNext;
    bool mHaveNow = false, mHaveBefore = false;
};

// A screen that shows fewer pictures a second than this would hold the game up at 60 (59.94 may be rounded to 59).
constexpr uint32_t kLeastScreenFor60 = 59;

// Whether the window may draw 60 pictures a second now. Drawing them must never slow the game down, so it stays at 30
// on a screen that shows fewer than 60 a second, and for a while on a computer that cannot draw that many.
class FrameRate {
  public:
    // Asked once a game frame. wanted is the setting; screenRate is how many pictures the screen shows a second (0:
    // not known). A change of the setting starts afresh.
    bool Sixty(bool wanted, uint32_t screenRate);

    // How long a game frame took that was drawn twice: 33 milliseconds when the computer keeps up. After half a second
    // of late frames the window rests at 30 for ten seconds, and each time after that for twice as long, up to five
    // minutes.
    void FrameTook(double milliseconds);

    static constexpr double kLateFrame = 40.0; // milliseconds
    static constexpr int kLateFrames = 15;
    static constexpr int kFirstRest = 10 * 30; // game frames
    static constexpr int kLongestRest = 300 * 30;

  private:
    bool mWanted = false;
    int mLate = 0;
    int mRest = 0;
    int mNextRest = kFirstRest;
};

} // namespace td

#endif
