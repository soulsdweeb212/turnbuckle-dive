// Checks the pictures between two of the game's frames (src/frame_blend.h), with frames made here, so no window is
// needed:
// - a thing is put halfway between its two places, turned half the way round and kept at its size; all of the way gives
//   the frame's own matrices, none of it the frame before's;
// - the parts of a body stay on it while it turns, also what hangs from a part, and a part that is new goes with it;
// - what jumps to another place, faces another way or takes another pose at once is left as the frame has it, with all
//   that hangs from it, and so is what is new; one part of a body may turn far;
// - a mesh is blended whole or not at all;
// - nothing is blended when the camera cuts, for the first frame, or after Forget;
// - when 60 pictures a second may be drawn (FrameRate): not on a slower screen, and not for a while on a computer that
//   cannot.
// Prints what failed and ends with code 1; ends with 0 when all is right.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

#include "frame_blend.h"

namespace {

int gFailures = 0;

void Expect(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        gFailures++;
    }
}

// A matrix as the game has them: a point (x, y, z, 1) times it.
struct Matrix {
    float m[4][4];
};

Matrix operator*(const Matrix& a, const Matrix& b) {
    Matrix out;

    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            out.m[i][j] = 0;
            for (int k = 0; k < 4; k++) {
                out.m[i][j] += a.m[i][k] * b.m[k][j];
            }
        }
    }
    return out;
}

// Turned about the upright axis, or about the line of sight, then sized and placed.
Matrix Upright(float degrees, float size, float x, float y, float z) {
    const float c = std::cos(degrees / 57.29578f) * size, s = std::sin(degrees / 57.29578f) * size;

    return { { { c, 0, -s, 0 }, { 0, size, 0, 0 }, { s, 0, c, 0 }, { x, y, z, 1 } } };
}

Matrix Rolled(float degrees, float size, float x, float y, float z) {
    const float c = std::cos(degrees / 57.29578f) * size, s = std::sin(degrees / 57.29578f) * size;

    return { { { c, s, 0, 0 }, { -s, c, 0, 0 }, { 0, 0, size, 0 }, { x, y, z, 1 } } };
}

// A camera at (x, y, z) that looks along -Z, turned about the upright axis: the world moved and turned to it, then a
// perspective with W the distance in front (the game's: 33 degrees, 4:3, from 100 to 4000).
Matrix Camera(float degrees, float x, float y, float z) {
    const Matrix place = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { -x, -y, -z, 1 } } };
    const Matrix view = { { { 2.53f, 0, 0, 0 }, { 0, 3.38f, 0, 0 }, { 0, 0, -1.05f, -1 }, { 0, 0, -205, 0 } } };

    return place * Upright(degrees, 1, 0, 0, 0) * view;
}

bool Near(const float a[4][4], const float b[4][4], float most = 0.02f) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            if (!(std::fabs(a[i][j] - b[i][j]) <= most)) {
                return false;
            }
        }
    }
    return true;
}

// The scene of one frame: objects, and a block for each, drawn with the matrix gMatrices[block].
Mtx gMatrices[64];

class Frame {
  public:
    explicit Frame(FrameScene& scene, const Matrix& camera) : mScene(scene) {
        std::memcpy(scene.camera, camera.m, sizeof(scene.camera));
        scene.object_count = 0;
        scene.block_count = 0;
    }

    // Adds an object, with the number `object`, on the parent of that place in the list (-1: none).
    int Add(uint32_t object, const Matrix& world, int parent = -1, const void* mesh = nullptr) {
        FrameObject& o = mScene.objects[mScene.object_count];
        FrameBlock& b = mScene.blocks[mScene.block_count];

        o.object = object;
        o.parent = parent;
        std::memcpy(o.world, world.m, sizeof(o.world));
        b.matrix = &gMatrices[mScene.block_count];
        b.mesh = mesh != nullptr ? mesh : b.matrix;
        b.object = mScene.object_count++;
        return mScene.block_count++;
    }

  private:
    FrameScene& mScene;
};

// The blended matrix of block `block`, or null when it is left as the frame has it.
const float (*At(const td::Matrices& matrices, int block))[4] {
    auto it = matrices.find(&gMatrices[block]);

    return it != matrices.end() ? it->second.mf : nullptr;
}

bool Is(const td::Matrices& matrices, int block, const Matrix& world, const Matrix& camera) {
    auto found = At(matrices, block);

    return found != nullptr && Near(found, (world * camera).m, 0.5f);
}

const Matrix kCamera = Camera(10, 300, 200, 900);

void CheckPlaces() {
    td::FrameBlender blender;
    const Matrix before = Upright(20, 0.5f, 100, 0, -50), now = Upright(80, 0.7f, 140, 20, -10);

    Frame a(blender.Scene(), kCamera);
    a.Add(1, before);
    blender.Next();
    Expect(blender.Blend(0.5f).empty(), "the first frame");
    Frame b(blender.Scene(), kCamera);
    b.Add(1, now);
    blender.Next();
    Expect(Is(blender.Blend(0.5f), 0, Upright(50, 0.6f, 120, 10, -30), kCamera), "halfway: place, turn and size");
    Expect(Is(blender.Blend(0.0f), 0, before, kCamera), "none of the way");
    Expect(Is(blender.Blend(1.0f), 0, now, kCamera), "all of the way");

    // The shorter way round, over the half turn; a mirrored thing; and a camera that moves with it.
    const Matrix mirror = { { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, -1, 0 }, { 0, 0, 0, 1 } } };
    const Matrix moved = Camera(14, 320, 200, 880);
    Frame c(blender.Scene(), kCamera);
    c.Add(1, Upright(170, 1, 0, 0, 0));
    c.Add(2, mirror * Upright(10, 1, 50, 0, 0));
    c.Add(3, Upright(-100, 1, 0, 0, 0));
    blender.Next();
    Frame d(blender.Scene(), kCamera);
    d.Add(1, Upright(-170, 1, 0, 0, 0));
    d.Add(2, mirror * Upright(40, 1, 50, 0, 0));
    d.Add(3, Upright(-80, 1, 0, 0, 0));
    blender.Next();
    Expect(Is(blender.Blend(0.5f), 0, Upright(180, 1, 0, 0, 0), kCamera), "the shorter way round");
    Expect(Is(blender.Blend(0.5f), 2, Upright(-90, 1, 0, 0, 0), kCamera), "the shorter way round, either way");
    Expect(Is(blender.Blend(0.5f), 1, mirror * Upright(25, 1, 50, 0, 0), kCamera), "a mirrored thing");
    Frame e(blender.Scene(), moved);
    e.Add(1, Upright(-170, 1, 0, 0, 0));
    blender.Next();
    Matrix between;
    for (int i = 0; i < 16; i++) {
        (&between.m[0][0])[i] = ((&kCamera.m[0][0])[i] + (&moved.m[0][0])[i]) / 2;
    }
    Expect(Is(blender.Blend(0.5f), 0, Upright(-170, 1, 0, 0, 0), between), "a moving camera");

    // With no size, or a shape that is no turn, the numbers themselves are mixed.
    const Matrix nothing = Upright(0, 0, 10, 0, 0);
    Frame f(blender.Scene(), kCamera);
    f.Add(1, nothing);
    blender.Next();
    Frame g(blender.Scene(), kCamera);
    g.Add(1, Upright(0, 1, 30, 0, 0));
    blender.Next();
    Expect(Is(blender.Blend(0.5f), 0, Upright(0, 0.5f, 20, 0, 0), kCamera), "a thing that grows from nothing");
}

void CheckBody() {
    td::FrameBlender blender;
    const Matrix arm = Rolled(0, 1, 30, 10, 0), raised = Rolled(40, 1, 30, 14, 0), hat = Rolled(5, 1, 0, 8, 0);

    Frame a(blender.Scene(), kCamera);
    int body = a.Add(1, Upright(0, 2, 0, 0, 0));
    int hand = a.Add(2, arm * Upright(0, 2, 0, 0, 0), body);
    a.Add(3, hat * arm * Upright(0, 2, 0, 0, 0), hand);
    blender.Next();
    Frame b(blender.Scene(), kCamera);
    body = b.Add(1, Upright(80, 2, 40, 0, 0));
    hand = b.Add(2, raised * Upright(80, 2, 40, 0, 0), body);
    b.Add(3, hat * raised * Upright(80, 2, 40, 0, 0), hand);
    b.Add(4, arm * Upright(80, 2, 40, 0, 0), body);
    blender.Next();

    td::Matrices half = blender.Blend(0.5f);
    const Matrix on = Upright(40, 2, 20, 0, 0);
    Expect(Is(half, 0, on, kCamera), "a body that turns");
    Expect(Is(half, 1, Rolled(20, 1, 30, 12, 0) * on, kCamera), "a part on a body that turns");
    Expect(Is(half, 2, hat * Rolled(20, 1, 30, 12, 0) * on, kCamera), "what hangs from a part");
    Expect(Is(half, 3, arm * on, kCamera), "a new part goes with the body");
}

// A body with ten parts, `turned` of them by so many degrees, at x.
void AddBody(FrameScene& scene, int turned, float degrees, float x, float facing = 0) {
    Frame frame(scene, kCamera);
    const Matrix place = Upright(facing, 1, x, 0, 0);
    int body = frame.Add(1, place);

    for (int i = 0; i < 10; i++) {
        frame.Add(10 + (uint32_t)i, Rolled(i < turned ? degrees : 0, 1, (float)(10 * i), 0, 0) * place, body);
    }
}

void CheckJumps() {
    td::FrameBlender blender;

    AddBody(blender.Scene(), 0, 0, 0);
    blender.Next();
    AddBody(blender.Scene(), 1, 120, 0);
    blender.Next();
    Expect(Is(blender.Blend(0.5f), 1, Rolled(60, 1, 0, 0, 0), kCamera), "one part that turns far");
    AddBody(blender.Scene(), 0, 0, 0);
    blender.Next();
    AddBody(blender.Scene(), 10, 50, 10);
    blender.Next();
    Expect(blender.Blend(0.5f).size() == 11, "all parts that turn by less than a pose does");
    AddBody(blender.Scene(), 8, -20, 10);
    blender.Next();
    td::Matrices half = blender.Blend(0.5f);
    Expect(half.size() == 1 && At(half, 0) != nullptr, "another pose: the parts stay");
    AddBody(blender.Scene(), 8, -20, 10 + 250);
    blender.Next();
    Expect(blender.Blend(0.5f).empty(), "a body in another place");
    AddBody(blender.Scene(), 8, -20, 10 + 250, 100);
    blender.Next();
    Expect(blender.Blend(0.5f).empty(), "a body that faces another way");
    AddBody(blender.Scene(), 8, -20, 10 + 250 + 150, 100);
    blender.Next();
    Expect(blender.Blend(0.5f).size() == 11, "a body that moves fast");

    // New things, a block that belongs to another object now, and meshes of two parts.
    static const int mesh = 0;
    Frame a(blender.Scene(), kCamera);
    a.Add(1, Upright(0, 1, 0, 0, 0), -1, &mesh);
    a.Add(2, Upright(0, 1, 0, 0, 0), -1, &mesh);
    a.Add(3, Upright(0, 1, 0, 0, 0));
    blender.Next();
    Frame b(blender.Scene(), kCamera);
    b.Add(1, Upright(0, 1, 10, 0, 0), -1, &mesh);
    b.Add(2, Upright(0, 1, 500, 0, 0), -1, &mesh);
    b.Add(3, Upright(0, 1, 10, 0, 0));
    b.Add(4, Upright(0, 1, 10, 0, 0));
    blender.Next();
    half = blender.Blend(0.5f);
    Expect(half.size() == 1 && At(half, 2) != nullptr, "a mesh with a part that jumped, and a new thing");
    // What hung from one thing and hangs from another now.
    Frame c(blender.Scene(), kCamera);
    c.Add(1, Upright(0, 1, 10, 0, 0));
    c.Add(3, Upright(0, 1, 10, 0, 0), c.Add(5, Upright(0, 1, 10, 0, 0)));
    blender.Next();
    half = blender.Blend(0.5f);
    Expect(half.size() == 1 && At(half, 0) != nullptr, "a thing on another parent");
}

void CheckCamera() {
    Expect(!td::IsCameraCut(kCamera.m, kCamera.m), "a camera at rest");
    Expect(!td::IsCameraCut(kCamera.m, Camera(21, 300, 200, 900).m), "a camera that turns");
    Expect(!td::IsCameraCut(kCamera.m, Camera(10, 370, 200, 820).m), "a camera that moves");
    Expect(td::IsCameraCut(kCamera.m, Camera(25, 300, 200, 900).m), "a cut: another direction");
    Expect(td::IsCameraCut(kCamera.m, Camera(10, 430, 200, 900).m), "a cut: another place");
    Expect(td::IsCameraCut(kCamera.m, Matrix{}.m), "no camera");

    td::FrameBlender blender;
    for (float degrees : { 10.0f, 60.0f }) {
        Frame frame(blender.Scene(), Camera(degrees, 300, 200, 900));
        frame.Add(1, Upright(0, 1, 0, 0, 0));
        blender.Next();
    }
    Expect(blender.Blend(0.5f).empty(), "nothing is blended over a cut");
    for (int i = 0; i < 2; i++) {
        Frame frame(blender.Scene(), kCamera);
        frame.Add(1, Upright(0, 1, 0, 0, 0));
        blender.Next();
    }
    Expect(blender.Blend(0.5f).size() == 1, "after the cut");
    blender.Forget();
    Expect(blender.Blend(0.5f).empty(), "after Forget");

    // Fast3D's fixed point holds no more.
    Frame a(blender.Scene(), kCamera);
    a.Add(1, Upright(0, 1, 30000, 0, 0));
    blender.Next();
    Frame b(blender.Scene(), kCamera);
    b.Add(1, Upright(0, 1, 30010, 0, 0));
    blender.Next();
    td::Matrices far = blender.Blend(0.5f);
    auto m = At(far, 0);
    Expect(m != nullptr && std::all_of(&m[0][0], &m[0][0] + 16, [](float v) { return std::fabs(v) < 32768.0f; }),
           "a thing too far away for the matrix");
}

void CheckRate() {
    td::FrameRate rate;

    Expect(!rate.Sixty(false, 60), "30 wanted");
    Expect(rate.Sixty(true, 60) && rate.Sixty(true, 59) && rate.Sixty(true, 144) && rate.Sixty(true, 0), "60 wanted");
    Expect(!rate.Sixty(true, 50) && !rate.Sixty(true, 30), "a slower screen");
    // Late frames with one in time among them, then half a second of them.
    for (int i = 0; i < 100; i++) {
        rate.FrameTook(i % 10 == 0 ? 33.4 : 50.0);
    }
    Expect(rate.Sixty(true, 60), "frames that are late now and then");
    for (int rest : { td::FrameRate::kFirstRest, td::FrameRate::kFirstRest * 2 }) {
        for (int i = 0; i < td::FrameRate::kLateFrames; i++) {
            rate.FrameTook(50.0);
        }
        int frames = 0;
        while (!rate.Sixty(true, 60) && frames < 100000) {
            frames++;
        }
        Expect(frames == rest - 1, "the rest of a computer that cannot draw 60");
        rate.FrameTook(33.4);
    }
    for (int i = 0; i < td::FrameRate::kLateFrames; i++) {
        rate.FrameTook(50.0);
    }
    Expect(!rate.Sixty(true, 60), "resting");
    Expect(!rate.Sixty(false, 60) && rate.Sixty(true, 60), "chosen again");
}

} // namespace

int main() {
    CheckPlaces();
    CheckBody();
    CheckJumps();
    CheckCamera();
    CheckRate();
    if (gFailures == 0) {
        std::printf("frame_blend: all right\n");
    }
    return gFailures == 0 ? 0 : 1;
}
