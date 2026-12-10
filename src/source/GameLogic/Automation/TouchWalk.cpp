#include "stdafx.h"
#include "GameLogic/Automation/TouchWalk.h"

#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Engine/AI/ZzzAI.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInterface.h"
#include "Render/Terrain/ZzzLodTerrain.h"
#include "Scenes/SceneCore.h"

#include <cmath>

extern int TargetX;
extern int TargetY;

namespace GameLogic::Automation::TouchWalk
{
namespace
{
// How far ahead, in tiles, the stick walks; a new walk starts before the hero reaches its end, so it never stops.
constexpr int kAheadTiles = 3;
// A walk that would take more steps than this to reach a tile so near goes round a wall: the hero waits instead.
constexpr int kMaxDetourSteps = kAheadTiles + 3;
// A turn of the stick sharper than this (the cosine between the old and the new direction) starts a new walk at once.
constexpr float kTurnCosine = 0.94f;
// Turns tried when the tile straight ahead is blocked, in degrees: the hero slides along a wall.
constexpr float kSlideDegrees[] = {0.f, 35.f, -35.f, 70.f, -70.f};
// Frames between two walks sent while the hero is still moving: each walk is a packet to the server.
constexpr int kFramesBetweenWalks = 8;

float s_screenX = 0.f;
float s_screenY = 0.f;
bool s_held = false;
// The map direction of the walk under way, to see the stick turn.
float s_walkX = 0.f;
float s_walkY = 0.f;
// Frames since the last walk was sent.
int s_framesSinceWalk = kFramesBetweenWalks;

bool InWorld()
{
    return SceneFlag == MAIN_SCENE && Hero != nullptr && Hero->Object.Live && Hero->Dead == 0;
}

bool Walkable(int x, int y)
{
    if (x < 0 || y < 0 || x >= TERRAIN_SIZE || y >= TERRAIN_SIZE)
    {
        return false;
    }
    return (TerrainWall[TERRAIN_INDEX(x, y)] & (TW_NOMOVE | TW_NOGROUND)) == 0;
}

// The stick's screen direction on the map, through the camera: where a tile step along x and along y fall on the
// screen around the hero. False when the camera does not show the hero.
bool MapDirection(float* outX, float* outY)
{
    const float* p = Hero->Object.Position;
    vec3_t alongX = {p[0] + TERRAIN_SCALE, p[1], p[2]};
    vec3_t alongY = {p[0], p[1] + TERRAIN_SCALE, p[2]};
    float hx = 0.f, hy = 0.f, xx = 0.f, xy = 0.f, yx = 0.f, yy = 0.f;
    if (!CameraProjection::WorldToWindowPixel(g_Camera, Hero->Object.Position, &hx, &hy) ||
        !CameraProjection::WorldToWindowPixel(g_Camera, alongX, &xx, &xy) ||
        !CameraProjection::WorldToWindowPixel(g_Camera, alongY, &yx, &yy))
    {
        return false;
    }
    const float ex0 = xx - hx, ex1 = xy - hy; // a step along x, on the screen
    const float ey0 = yx - hx, ey1 = yy - hy; // a step along y
    const float det = ex0 * ey1 - ey0 * ex1;
    if (std::fabs(det) < 1e-3f)
    {
        return false;
    }
    float a = (s_screenX * ey1 - ey0 * s_screenY) / det;
    float b = (ex0 * s_screenY - s_screenX * ex1) / det;
    const float length = std::sqrt(a * a + b * b);
    if (length < 1e-6f)
    {
        return false;
    }
    *outX = a / length;
    *outY = b / length;
    return true;
}

// Starts a walk of a few steps toward the tile kAheadTiles along (dirX, dirY), or along a wall beside it. False when
// every way is blocked.
bool WalkToward(float dirX, float dirY)
{
    for (const float degrees : kSlideDegrees)
    {
        const float radians = degrees * 3.14159265f / 180.f;
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        const float wx = dirX * c - dirY * s;
        const float wy = dirX * s + dirY * c;

        for (int ahead = kAheadTiles; ahead >= 1; --ahead)
        {
            const int tx = Hero->PositionX + static_cast<int>(std::lround(wx * ahead));
            const int ty = Hero->PositionY + static_cast<int>(std::lround(wy * ahead));
            if ((tx == Hero->PositionX && ty == Hero->PositionY) || !Walkable(tx, ty))
            {
                continue;
            }
            PATH_t path;
            if (!PathFinding2(Hero->PositionX, Hero->PositionY, tx, ty, &path) || path.PathNum < 2 ||
                path.PathNum > kMaxDetourSteps)
            {
                continue;
            }

            Hero->Path.Lock.lock();
            for (int step = 0; step < path.PathNum; ++step)
            {
                Hero->Path.PathX[step] = path.PathX[step];
                Hero->Path.PathY[step] = path.PathY[step];
            }
            Hero->Path.PathNum = path.PathNum;
            Hero->Path.CurrentPath = 0;
            Hero->Path.CurrentPathFloat = 0;
            Hero->Path.Lock.unlock();

            TargetX = tx;
            TargetY = ty;
            Hero->MovementType = MOVEMENT_MOVE;
            SendMove(Hero, &Hero->Object);
            s_walkX = dirX;
            s_walkY = dirY;
            s_framesSinceWalk = 0;
            return true;
        }
    }
    return false;
}
} // namespace

void SetDirection(float screenX, float screenY)
{
    const bool held = screenX != 0.f || screenY != 0.f;
    s_screenX = screenX;
    s_screenY = screenY;
    if (s_held && !held)
    {
        s_held = false;
        StopHero();
        return;
    }
    s_held = held;
}

bool IsHeld()
{
    return s_held;
}

void StopHero()
{
    if (!InWorld() || !Hero->Movement)
    {
        return;
    }
    // The hero ends its walk on the tile it is stepping onto (PositionX/Y). An empty path would not stop it: a moving
    // character with no path left walks on along its facing, through walls.
    Hero->Path.Lock.lock();
    if (Hero->Path.PathNum == 1 && Hero->Path.PathX[0] == Hero->PositionX && Hero->Path.PathY[0] == Hero->PositionY)
    {
        Hero->Path.Lock.unlock();
        return; // already stopping there
    }
    Hero->Path.PathX[0] = static_cast<BYTE>(Hero->PositionX);
    Hero->Path.PathY[0] = static_cast<BYTE>(Hero->PositionY);
    Hero->Path.PathNum = 1;
    Hero->Path.CurrentPath = 0;
    Hero->Path.CurrentPathFloat = 0;
    Hero->Path.Lock.unlock();
    TargetX = Hero->PositionX;
    TargetY = Hero->PositionY;
    Hero->MovementType = MOVEMENT_MOVE;
    SendMove(Hero, &Hero->Object);
}

void Tick()
{
    if (s_framesSinceWalk < kFramesBetweenWalks)
    {
        ++s_framesSinceWalk;
    }
    if (!s_held || !InWorld())
    {
        return;
    }
    float dirX = 0.f;
    float dirY = 0.f;
    if (!MapDirection(&dirX, &dirY))
    {
        return;
    }

    // A new walk when the hero stands, nears the end of the one under way, or the stick turned.
    const PATH_t& path = Hero->Path;
    const bool nearEnd = path.PathNum < 2 || path.CurrentPath >= path.PathNum - 2;
    const bool turned = dirX * s_walkX + dirY * s_walkY < kTurnCosine;
    if (Hero->Movement && ((!nearEnd && !turned) || s_framesSinceWalk < kFramesBetweenWalks))
    {
        return;
    }
    if (!WalkToward(dirX, dirY))
    {
        // Every way is blocked: the hero stops at the wall rather than walking into it.
        StopHero();
        s_walkX = dirX;
        s_walkY = dirY;
    }
}
} // namespace GameLogic::Automation::TouchWalk
