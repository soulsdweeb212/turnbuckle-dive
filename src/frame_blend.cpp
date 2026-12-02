#include "frame_blend.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace td {
namespace {

// What counts as a jump, in degrees and the game's units a frame. Measured over 21000 frames of the intro, the menus,
// the entrances and a match: the camera that follows the action turns by up to 11.4 degrees and moves by up to 108, and
// cuts turn by 14.8 or more or move by 127 or more. The menus' moving parts, the fastest things, move by up to 172, and
// things that appear in another place jump by 214 or more.
constexpr float kMostCameraTurn = 13.0f;
constexpr float kMostCameraMove = 118.0f;
constexpr float kMostMove = 190.0f;
// What faces another way altogether is put there at once, as the game does: a picture of it halfway round would show a
// turn that is not in the game. One part of a body may turn as far as it likes, since a kicking leg is really on its way
// round; but when this share of the parts jump, or turn further than kPoseTurn, the body takes another pose at once, as
// when two wrestlers lock up. In a match's 9000 frames a wrestler's 33 parts did so: up to 6 of them in strikes and
// throws, 7 or more when the pose changed.
constexpr float kMostTurn = 90.0f;
constexpr float kPoseTurn = 60.0f;
constexpr float kPoseShare = 0.2f;

// Fast3D turns a replacement into 16.16 fixed point, which holds -32768 to just under 32768.
constexpr float kMostEntry = 32767.0f;

constexpr float kDegrees = 57.29578f;

float Dot(const float a[3], const float b[3]) {
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

float Distance(const float a[3], const float b[3]) {
    const float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };

    return std::sqrt(Dot(d, d));
}

float Determinant(const float m[3][3]) {
    return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
           m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

float Mix(float a, float b, float part) {
    return a + (b - a) * part;
}

struct Camera {
    float forward[3]; // where it looks, a vector of length 1
    float eye[3];     // where it is
    bool valid;
};

// Reads the camera back out of its matrix. A point (x, y, z, 1) times the matrix gives the picture's X, Y, depth and W:
// W is the distance in front of the camera, so its column points where the camera looks; and at the camera itself X, Y
// and W are all 0, three equations for its place (solved with Cramer's rule).
Camera ReadCamera(const float m[4][4]) {
    Camera camera = {};
    const float length = std::sqrt(m[0][3] * m[0][3] + m[1][3] * m[1][3] + m[2][3] * m[2][3]);
    const int columns[3] = { 0, 1, 3 };
    float a[3][3];

    // One row per equation.
    for (int row = 0; row < 3; row++) {
        for (int i = 0; i < 3; i++) {
            a[row][i] = m[i][columns[row]];
        }
    }
    const float whole = Determinant(a);
    if (!(length > 0.0f) || whole == 0.0f || !std::isfinite(whole)) {
        return camera;
    }
    for (int i = 0; i < 3; i++) {
        float replaced[3][3];

        std::copy(&a[0][0], &a[0][0] + 9, &replaced[0][0]);
        for (int row = 0; row < 3; row++) {
            replaced[row][i] = -m[3][columns[row]];
        }
        camera.eye[i] = Determinant(replaced) / whole;
        camera.forward[i] = m[i][3] / length;
    }
    camera.valid = true;
    return camera;
}

// A place in the world or on a parent: a point (x, y, z) is at x * axes[0] + y * axes[1] + z * axes[2] + at.
struct Place {
    float axes[3][3];
    float at[3];
};

Place ReadPlace(const float m[4][4]) {
    Place place;

    for (int i = 0; i < 3; i++) {
        std::copy(m[i], m[i] + 3, place.axes[i]);
    }
    std::copy(m[3], m[3] + 3, place.at);
    return place;
}

// v times the axes' matrix. out is not v.
void Through(const float v[3], const float axes[3][3], float out[3]) {
    for (int j = 0; j < 3; j++) {
        out[j] = v[0] * axes[0][j] + v[1] * axes[1][j] + v[2] * axes[2][j];
    }
}

// The place in the world of what is at `place` on a parent at `parent`.
Place Onto(const Place& place, const Place& parent) {
    Place out;

    for (int i = 0; i < 3; i++) {
        Through(place.axes[i], parent.axes, out.axes[i]);
    }
    Through(place.at, parent.axes, out.at);
    for (int j = 0; j < 3; j++) {
        out.at[j] += parent.at[j];
    }
    return out;
}

// The opposite: where on the parent something at `place` in the world is. False when the parent has no size.
bool Off(const Place& place, const Place& parent, Place* out) {
    const float(*p)[3] = parent.axes;
    const float whole = Determinant(p);
    float inverse[3][3];

    if (!(std::fabs(whole) > 1e-12f)) {
        return false;
    }
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            const int r0 = (j + 1) % 3, r1 = (j + 2) % 3, c0 = (i + 1) % 3, c1 = (i + 2) % 3;

            inverse[i][j] = (p[r0][c0] * p[r1][c1] - p[r0][c1] * p[r1][c0]) / whole;
        }
    }
    const float from[3] = { place.at[0] - parent.at[0], place.at[1] - parent.at[1], place.at[2] - parent.at[2] };

    for (int i = 0; i < 3; i++) {
        Through(place.axes[i], inverse, out->axes[i]);
    }
    Through(from, inverse, out->at);
    return true;
}

// A place's turn (as a quaternion: x, y, z, w) and its size along each axis, whose third is below 0 for a mirrored one.
struct Turn {
    float q[4];
    float size[3];
};

// False for axes that are no turn and sizes: one has no length, or they are not square to each other.
bool ReadTurn(const float axes[3][3], Turn* out) {
    float m[3][3];

    for (int i = 0; i < 3; i++) {
        out->size[i] = std::sqrt(Dot(axes[i], axes[i]));
        if (!(out->size[i] > 1e-6f)) {
            return false;
        }
        for (int j = 0; j < 3; j++) {
            m[i][j] = axes[i][j] / out->size[i];
        }
    }
    if (std::fabs(Dot(m[0], m[1])) > 0.05f || std::fabs(Dot(m[0], m[2])) > 0.05f || std::fabs(Dot(m[1], m[2])) > 0.05f) {
        return false;
    }
    if (Determinant(m) < 0.0f) {
        out->size[2] = -out->size[2];
        for (float& value : m[2]) {
            value = -value;
        }
    }
    // The usual conversion: from the largest of the four parts, so nothing is divided by a small number.
    const float squares[4] = { 1 + m[0][0] - m[1][1] - m[2][2], 1 - m[0][0] + m[1][1] - m[2][2],
                               1 - m[0][0] - m[1][1] + m[2][2], 1 + m[0][0] + m[1][1] + m[2][2] };
    const int largest = (int)(std::max_element(squares, squares + 4) - squares);
    const float twice = std::sqrt(std::max(squares[largest], 1e-12f));
    const float over = 0.5f / twice;

    if (largest == 3) {
        out->q[0] = (m[1][2] - m[2][1]) * over;
        out->q[1] = (m[2][0] - m[0][2]) * over;
        out->q[2] = (m[0][1] - m[1][0]) * over;
    } else {
        const int i = largest, j = (i + 1) % 3, k = (i + 2) % 3;

        out->q[j] = (m[i][j] + m[j][i]) * over;
        out->q[k] = (m[i][k] + m[k][i]) * over;
        out->q[3] = (m[j][k] - m[k][j]) * over;
    }
    out->q[largest] = 0.5f * twice;
    return true;
}

void WriteTurn(const Turn& turn, float axes[3][3]) {
    const float x = turn.q[0], y = turn.q[1], z = turn.q[2], w = turn.q[3];
    const float m[3][3] = { { 1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w) },
                            { 2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w) },
                            { 2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y) } };

    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            axes[i][j] = m[i][j] * turn.size[i];
        }
    }
}

float QuaternionDot(const Turn& a, const Turn& b) {
    return a.q[0] * b.q[0] + a.q[1] * b.q[1] + a.q[2] * b.q[2] + a.q[3] * b.q[3];
}

// By how many degrees the turn changes from one place to another; 0 when one of them has no turn.
float Turned(const Place& before, const Place& now) {
    Turn a, b;

    if (!ReadTurn(before.axes, &a) || !ReadTurn(now.axes, &b)) {
        return 0.0f;
    }
    return 2.0f * std::acos(std::min(std::fabs(QuaternionDot(a, b)), 1.0f)) * kDegrees;
}

Place BlendPlaces(const Place& before, const Place& now, float part) {
    Place out;
    Turn a, b;

    for (int i = 0; i < 3; i++) {
        out.at[i] = Mix(before.at[i], now.at[i], part);
    }
    if (ReadTurn(before.axes, &a) && ReadTurn(now.axes, &b) && (a.size[2] < 0.0f) == (b.size[2] < 0.0f)) {
        // Along the shorter way round (a quaternion and its negative are the same turn). Scaled back to length 1, the
        // mixture is exactly halfway at a half, and near enough elsewhere.
        const float way = QuaternionDot(a, b) < 0.0f ? -1.0f : 1.0f;
        Turn turn;
        float length = 0.0f;

        for (int i = 0; i < 4; i++) {
            turn.q[i] = Mix(a.q[i], b.q[i] * way, part);
            length += turn.q[i] * turn.q[i];
        }
        length = std::sqrt(length);
        for (float& value : turn.q) {
            value /= length;
        }
        for (int i = 0; i < 3; i++) {
            turn.size[i] = Mix(a.size[i], b.size[i], part);
        }
        WriteTurn(turn, out.axes);
    } else {
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++) {
                out.axes[i][j] = Mix(before.axes[i][j], now.axes[i][j], part);
            }
        }
    }
    return out;
}

// The objects' places part of the way from one frame to the next.
class ObjectBlend {
  public:
    ObjectBlend(const FrameScene& before, const FrameScene& now, float part) : mNow(now) {
        std::unordered_map<uint32_t, int> numbers((size_t)before.object_count);
        std::vector<int> parts((size_t)now.object_count), jumped((size_t)now.object_count);

        for (int i = 0; i < before.object_count; i++) {
            numbers[before.objects[i].object] = i;
        }
        mObjects.resize((size_t)now.object_count);
        for (int i = 0; i < now.object_count; i++) {
            Find(before, numbers, i);
        }
        for (int i = 0; i < now.object_count; i++) {
            const Object& object = mObjects[(size_t)i];
            const int parent = now.objects[i].parent;

            if (object.hangs && object.known) {
                parts[(size_t)parent]++;
                jumped[(size_t)parent] +=
                    Distance(object.before.at, object.now.at) > kMostMove || Turned(object.before, object.now) > kPoseTurn;
            }
        }
        // An object comes before what hangs from it.
        for (int i = 0; i < now.object_count; i++) {
            Blend(i, part);
            mObjects[(size_t)i].poseJumped =
                jumped[(size_t)i] > 0 && (float)jumped[(size_t)i] >= (float)parts[(size_t)i] * kPoseShare;
        }
    }

    // Null when the object is drawn as the frame now has it.
    const Place* At(int object) const {
        return mObjects[(size_t)object].moves ? &mObjects[(size_t)object].place : nullptr;
    }

  private:
    struct Object {
        Place before, now;       // where it was and is: on its parent when it hangs from one, else in the world
        bool hangs = false;      // whether now is on a parent
        bool known = false;      // whether before is known, on the same parent or also on none
        bool poseJumped = false; // whether what hangs from it takes another pose
        bool moves = false;      // whether it is drawn at `place`, in the world, rather than where it is now
        Place place;
    };

    void Find(const FrameScene& before, const std::unordered_map<uint32_t, int>& numbers, int i) {
        const FrameObject& now = mNow.objects[i];
        const auto it = numbers.find(now.object);
        const FrameObject* was = it != numbers.end() ? &before.objects[it->second] : nullptr;
        Object& object = mObjects[(size_t)i];
        const Place inWorld = ReadPlace(now.world);

        object.now = inWorld;
        if (now.parent >= 0) {
            object.hangs = Off(inWorld, ReadPlace(mNow.objects[now.parent].world), &object.now);
            object.known = object.hangs && was != nullptr && was->parent >= 0 &&
                           before.objects[was->parent].object == mNow.objects[now.parent].object &&
                           Off(ReadPlace(was->world), ReadPlace(before.objects[was->parent].world), &object.before);
        }
        if (!object.hangs && was != nullptr) {
            object.before = ReadPlace(was->world);
            object.known = now.parent < 0 && was->parent < 0;
        }
    }

    void Blend(int i, float part) {
        Object& object = mObjects[(size_t)i];

        if (object.hangs) {
            const Object& parent = mObjects[(size_t)mNow.objects[i].parent];

            if (!parent.moves || parent.poseJumped) {
                return;
            }
            // A part that is new on its parent, or was elsewhere on it, goes along with the parent.
            const bool together = object.known && Distance(object.before.at, object.now.at) <= kMostMove;

            object.place = Onto(together ? BlendPlaces(object.before, object.now, part) : object.now, parent.place);
            object.moves = true;
        } else if (object.known && Distance(object.before.at, object.now.at) <= kMostMove &&
                   Turned(object.before, object.now) <= kMostTurn) {
            object.place = BlendPlaces(object.before, object.now, part);
            object.moves = true;
        }
    }

    const FrameScene& mNow;
    std::vector<Object> mObjects;
};

} // namespace

bool IsCameraCut(const float before[4][4], const float now[4][4]) {
    const Camera a = ReadCamera(before);
    const Camera b = ReadCamera(now);

    if (!a.valid || !b.valid) {
        return true;
    }
    const float turn = std::acos(std::clamp(Dot(a.forward, b.forward), -1.0f, 1.0f)) * kDegrees;

    return turn > kMostCameraTurn || Distance(a.eye, b.eye) > kMostCameraMove;
}

FrameBlender::FrameBlender()
    : mNow(std::make_unique<FrameScene>()), mBefore(std::make_unique<FrameScene>()),
      mNext(std::make_unique<FrameScene>()) {
}

FrameBlender::~FrameBlender() = default;

FrameScene& FrameBlender::Scene() {
    return *mNext;
}

void FrameBlender::Next() {
    // The oldest is what the next frame is read into.
    std::swap(mBefore, mNow);
    std::swap(mNow, mNext);
    mHaveBefore = mHaveNow;
    mHaveNow = true;
}

void FrameBlender::Forget() {
    mHaveNow = mHaveBefore = false;
}

Matrices FrameBlender::Blend(float part) const {
    Matrices out;

    if (!mHaveNow || !mHaveBefore || IsCameraCut(mBefore->camera, mNow->camera)) {
        return out;
    }
    float camera[4][4];
    for (int row = 0; row < 4; row++) {
        for (int column = 0; column < 4; column++) {
            camera[row][column] = Mix(mBefore->camera[row][column], mNow->camera[row][column], part);
        }
    }
    const ObjectBlend objects(*mBefore, *mNow, part);

    for (int first = 0, end; first < mNow->block_count; first = end) {
        // A mesh's blocks follow each other, and go together or not at all.
        bool whole = true;

        for (end = first; end < mNow->block_count && mNow->blocks[end].mesh == mNow->blocks[first].mesh; end++) {
            whole = whole && objects.At(mNow->blocks[end].object) != nullptr;
        }
        for (int i = first; whole && i < end; i++) {
            const Place& place = *objects.At(mNow->blocks[i].object);
            MtxF& m = out[static_cast<Mtx*>(const_cast<void*>(mNow->blocks[i].matrix))];

            for (int row = 0; row < 4; row++) {
                const float* v = row < 3 ? place.axes[row] : place.at;

                for (int column = 0; column < 4; column++) {
                    const float value = v[0] * camera[0][column] + v[1] * camera[1][column] + v[2] * camera[2][column] +
                                        (row < 3 ? 0.0f : camera[3][column]);

                    m.mf[row][column] = std::clamp(value, -kMostEntry, kMostEntry);
                }
            }
        }
    }
    return out;
}

bool FrameRate::Sixty(bool wanted, uint32_t screenRate) {
    if (wanted != mWanted) {
        mWanted = wanted;
        mLate = 0;
        mRest = 0;
        mNextRest = kFirstRest;
    }
    if (mRest > 0) {
        mRest--;
    }
    return mWanted && mRest == 0 && (screenRate == 0 || screenRate >= kLeastScreenFor60);
}

void FrameRate::FrameTook(double milliseconds) {
    mLate = milliseconds > kLateFrame ? mLate + 1 : 0;
    if (mLate == kLateFrames) {
        mLate = 0;
        mRest = mNextRest;
        mNextRest = std::min(mNextRest * 2, kLongestRest);
    }
}

} // namespace td
