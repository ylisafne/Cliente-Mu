#pragma once

// The bow and crossbow skills the server answers as area skills (Triple Shot, the crossbow's Blast): the
// hero draws their arrows when it shoots, as Multi-Shot does, and the end of the attack draws none for it. The server
// says nothing to the hero when such a shot hits no one, so arrows that waited for its answer were often never drawn
// although the bow had sounded. The arrows are only a picture: the server alone decides what a shot hits. Penetration
// is not one: its arrow follows a gathering the attack's timer draws (AttackStage).

#include "Core/Globals/_enum.h"

namespace GameLogic::Combat::ArrowSkills
{
[[nodiscard]] constexpr bool IsDrawnAtCast(int skill)
{
    switch (skill)
    {
    case AT_SKILL_TRIPLE_SHOT:
    case AT_SKILL_TRIPLE_SHOT_STR:
    case AT_SKILL_TRIPLE_SHOT_MASTERY:
    case AT_SKILL_BLAST_CROSSBOW4:
        return true;
    default:
        return false;
    }
}
} // namespace GameLogic::Combat::ArrowSkills
