// Walking with a phone's joystick, where there is no mouse to hold on the ground.
//
// The browser build's page sends the stick's direction as it is on the screen. Each frame of the main scene, Tick()
// turns it into a direction on the map through the camera, and walks the hero a few tiles that way through the path
// finder, as a held mouse does: a blocked tile is walked around, or the hero turns along the wall, or waits. Letting
// go stops the hero on the tile it is stepping onto, and the server is told so: no walk is left running, as a
// released mouse leaves one to its end.
#pragma once

namespace GameLogic::Automation::TouchWalk
{
// The stick's direction on the screen: x to the right, y down, any length. (0, 0) lets go.
void SetDirection(float screenX, float screenY);

// Whether the stick is held in a direction.
[[nodiscard]] bool IsHeld();

// Stops the hero where it stands: the tile it is stepping onto ends its path, and the server is sent that walk.
void StopHero();

// One step of the held stick; called every frame of the main scene. Nothing when the stick is let go.
void Tick();
} // namespace GameLogic::Automation::TouchWalk
