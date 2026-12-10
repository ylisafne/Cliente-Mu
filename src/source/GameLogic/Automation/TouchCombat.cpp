#include "stdafx.h"
#include "GameLogic/Automation/TouchCombat.h"

#include "GameLogic/Automation/Attack.h"
#include "GameLogic/Automation/Skill.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInfomation.h"
#include "Scenes/SceneCore.h"

#include <algorithm>
#include <cstdlib>

extern int SelectedCharacter;

namespace GameLogic::Automation::TouchCombat
{
namespace
{
// How far, in tiles, a held button looks for a monster, and how far the path finder may walk past the reach to it:
// about what a player sees around the hero on a phone's screen.
constexpr int kReachTiles = 8;

bool s_skillHeld = false;
bool s_basicAttackHeld = false;

int TileDistance(const CHARACTER* a, const CHARACTER* b)
{
    return std::max(std::abs(a->PositionX - b->PositionX), std::abs(a->PositionY - b->PositionY));
}

bool CanBeHit(CHARACTER* c)
{
    return c != nullptr && c != Hero && c->Object.Live && IsMonster(c) && c->Dead == 0 &&
           TileDistance(Hero, c) <= kReachTiles;
}

// The key of the monster to act on: the player's own selection when it still can be hit, else the nearest one in
// reach. -1 when there is none.
int ChooseTargetKey()
{
    if (SelectedCharacter >= 0 && SelectedCharacter < MAX_CHARACTERS_CLIENT &&
        CanBeHit(&CharactersClient[SelectedCharacter]))
    {
        return CharactersClient[SelectedCharacter].Key;
    }

    int bestKey = -1;
    int bestDistance = kReachTiles + 1;
    for (int index = 0; index < MAX_CHARACTERS_CLIENT; ++index)
    {
        CHARACTER* c = &CharactersClient[index];
        if (!CanBeHit(c))
        {
            continue;
        }
        const int distance = TileDistance(Hero, c);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestKey = c->Key;
        }
    }
    return bestKey;
}

// The hero's current skill, AT_SKILL_UNDEFINED when it has none (or a pet command is current).
ActionSkillType CurrentSkill()
{
    if (CharacterAttribute == nullptr || Hero->CurrentSkill >= MAX_MAGIC)
    {
        return AT_SKILL_UNDEFINED;
    }
    return CharacterAttribute->Skill[Hero->CurrentSkill];
}

void AttackNearest()
{
    const int targetKey = ChooseTargetKey();
    if (targetKey != -1)
    {
        (void)AttackObject(targetKey, false, kReachTiles);
    }
}

void CastHeldSkill()
{
    const ActionSkillType skill = CurrentSkill();
    if (skill <= AT_SKILL_UNDEFINED)
    {
        AttackNearest();
        return;
    }

    const int targetKey = ChooseTargetKey();
    if (targetKey != -1)
    {
        (void)CastSkill(skill, true, targetKey, false, kReachTiles);
        return;
    }
    // No monster near: on the ground at the hero's feet, as a right click there.
    (void)CastSkill(skill, false, -1, false, kReachTiles);
}
} // namespace

void SetSkillHeld(bool held)
{
    s_skillHeld = held;
}

void SetBasicAttackHeld(bool held)
{
    s_basicAttackHeld = held;
}

void ReleaseAll()
{
    s_skillHeld = false;
    s_basicAttackHeld = false;
}

bool IsSkillHeld()
{
    return s_skillHeld;
}

bool IsBasicAttackHeld()
{
    return s_basicAttackHeld;
}

void Tick()
{
    if (!s_skillHeld && !s_basicAttackHeld)
    {
        return;
    }
    if (SceneFlag != MAIN_SCENE || Hero == nullptr || !Hero->Object.Live || Hero->Dead > 0)
    {
        return;
    }

    if (s_skillHeld)
    {
        CastHeldSkill();
    }
    else
    {
        AttackNearest();
    }
}
} // namespace GameLogic::Automation::TouchCombat
