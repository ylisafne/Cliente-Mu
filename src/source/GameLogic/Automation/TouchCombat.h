// Combat for a touch screen, where there is no cursor to put on a monster.
//
// The phone page's skill buttons and attack button hold one of two states while a finger is down: a skill held
// (the hero's current skill, picked by the button) or the plain attack held. Each frame of the main scene, Tick()
// acts on the state as the MU Helper acts on its targets: the monster the player selected when it can still be hit,
// else the nearest one in reach, through the same casting and attacking the helper uses (Skill.h, Attack.h). A held
// skill with no monster near is cast where the hero stands, as a right click on the ground would.
#pragma once

namespace GameLogic::Automation::TouchCombat
{
// Holds or lets go of the hero's current skill.
void SetSkillHeld(bool held);
// Holds or lets go of the plain attack.
void SetBasicAttackHeld(bool held);
// Lets go of both (a scene change, the page hidden).
void ReleaseAll();

[[nodiscard]] bool IsSkillHeld();
[[nodiscard]] bool IsBasicAttackHeld();

// One step of what is held; called every frame of the main scene. Nothing when nothing is held.
void Tick();
} // namespace GameLogic::Automation::TouchCombat
