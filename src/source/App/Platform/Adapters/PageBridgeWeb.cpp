// What the browser build's page (src/web/index.html) asks the game, for its touch controls: which scene runs, where the
// hero stands on the canvas (the joystick walks from there) and whether a text field takes the keyboard (the controls
// make way for it). The controls act through the same pointer and key events a mouse and a keyboard send.
// The page shows a login form of its own (with the account's registration) in place of the game's login window, on
// every device: it hides the window (mu_web_login_replace) and hands what the player typed to the login
// (mu_web_login_*). On a phone the game's own fields couldn't open the device's keyboard either.
// Without a cursor to put on a monster, the page's skill buttons read the hero's skills (mu_web_skill_*, their icon
// cells in the game's icon atlases and their cooldown), pick one and hold it, or hold the plain attack: the game then
// casts on the selected or the nearest monster (GameLogic/Automation/TouchCombat.h).
// cmake/targets/web.cmake keeps these functions in the link (-u), as nothing in the game calls them.
#include "stdafx.h"

#include "Camera/CameraProjection.h"
#include "Camera/CameraState.h"
#include "Core/Platform/GameWindow.h"
#include "Data/GameData/SkillData/SkillDatabase.h"
#include "Engine/Object/ZzzInfomation.h"
#include "GameLogic/Automation/TouchCombat.h"
#include "GameLogic/Automation/TouchWalk.h"
#include "Engine/Object/ZzzCharacter.h"
#include "Engine/Object/ZzzInterface.h"
#include "Scenes/SceneCore.h"
#include "UI/Windows/LoginWin.h"
#include "UI/Windows/MsgWin.h"
#include "UI/HUD/SkillList.h"
#include "UI/HUD/Skills/SkillIconAtlas.h"
#include "UI/HUD/Skills/SkillRowIcon.h"
#include "UI/Core/WindowSystem.h"
#include "UI/Windows/SysMenuWin.h"

#include <SDL3/SDL_keyboard.h>
#include <emscripten/emscripten.h>

#include <algorithm>
#include <string>

extern CHARACTER* Hero;
extern int TargetX;
extern int TargetY;

namespace
{
// The page's login form, filled one character at a time: the page needs no access to the game's memory for it.
std::wstring s_webLoginUsername;
std::wstring s_webLoginPassword;

enum class WebLoginField : int
{
    Username = 0,
    Password = 1,
};

// The skill in the hero's skill slot, AT_SKILL_UNDEFINED for an empty slot or one out of the list.
ActionSkillType SkillInSlot(int slot)
{
    if (CharacterAttribute == nullptr || slot < 0 || slot >= MAX_MAGIC)
    {
        return AT_SKILL_UNDEFINED;
    }
    const ActionSkillType skill = CharacterAttribute->Skill[slot];
    return skill > AT_SKILL_UNDEFINED && g_SkillDatabase.Find(skill) != nullptr ? skill : AT_SKILL_UNDEFINED;
}
} // namespace

extern "C"
{
// The scene (EGameScene): the controls show in MAIN_SCENE only.
EMSCRIPTEN_KEEPALIVE int mu_web_scene()
{
    return static_cast<int>(SceneFlag);
}

// The hero's feet on the canvas, in its CSS pixels, packed for the page without memory access: x times
// kPackedPositionScale plus y. -1 without a hero or when the hero is off the view.
EMSCRIPTEN_KEEPALIVE int mu_web_hero_screen_position()
{
    constexpr int kPackedPositionScale = 65536;
    if (SceneFlag != MAIN_SCENE || Hero == nullptr || !Hero->Object.Live)
    {
        return -1;
    }
    float x = 0.0f;
    float y = 0.0f;
    if (!CameraProjection::WorldToWindowPixel(g_Camera, Hero->Object.Position, &x, &y) || x < 0.0f || y < 0.0f ||
        x >= kPackedPositionScale / 2 || y >= kPackedPositionScale)
    {
        return -1;
    }
    return static_cast<int>(x) * kPackedPositionScale + static_cast<int>(y);
}

// 1 while a text field (chat, a dialog's input) takes typed text.
EMSCRIPTEN_KEEPALIVE int mu_web_text_input_active()
{
    SDL_Window* window = Core::Platform::GameWindow();
    return window != nullptr && SDL_TextInputActive(window) ? 1 : 0;
}

// 1 while the login window waits for the account and password, with no message or menu over it.
EMSCRIPTEN_KEEPALIVE int mu_web_login_shown()
{
    const bool shown = SceneFlag == LOG_IN_SCENE && g_LoginWin.IsVisible() && !g_MsgWin.IsVisible() &&
                       !g_SysMenuWin.IsVisible();
    return shown ? 1 : 0;
}

// Starts a new pair of credentials from the page's form.
EMSCRIPTEN_KEEPALIVE void mu_web_login_clear()
{
    s_webLoginUsername.clear();
    s_webLoginPassword.clear();
}

// Adds one character (a Unicode code point) to the username (field 0) or the password (field 1).
EMSCRIPTEN_KEEPALIVE void mu_web_login_put(int field, int codePoint)
{
    if (codePoint <= 0)
    {
        return;
    }
    std::wstring& target =
        field == static_cast<int>(WebLoginField::Password) ? s_webLoginPassword : s_webLoginUsername;
    const size_t limit = field == static_cast<int>(WebLoginField::Password) ? MAX_PASSWORD_SIZE : MAX_USERNAME_SIZE;
    if (target.size() < limit)
    {
        target.push_back(static_cast<wchar_t>(codePoint));
    }
}

// Logs in with the credentials the page put, as the login window's OK does. 0 when the login can't go out now: the
// login then put the window away (CLoginWin::SubmitCredentials), so one still up means nothing went out.
EMSCRIPTEN_KEEPALIVE int mu_web_login_submit()
{
    const bool ready = mu_web_login_shown() == 1 && !s_webLoginUsername.empty() && !s_webLoginPassword.empty();
    if (ready)
    {
        g_LoginWin.SubmitCredentials(s_webLoginUsername.c_str(), s_webLoginPassword.c_str());
    }
    s_webLoginPassword.clear();
    return ready && !g_LoginWin.IsVisible() ? 1 : 0;
}

// The page shows its login form in place of the game's login window (1), or lets the window show (0).
EMSCRIPTEN_KEEPALIVE void mu_web_login_replace(int replaced)
{
    g_LoginWin.SetReplacedByPage(replaced != 0);
}

// Back to the server list, as the login window's Cancel does; nothing while the window doesn't wait for the account.
EMSCRIPTEN_KEEPALIVE void mu_web_login_cancel()
{
    if (mu_web_login_shown() == 1)
    {
        g_LoginWin.Cancel();
    }
}

// The number of hero skill slots the page may ask about (mu_web_skill_type and the others take a slot below it).
EMSCRIPTEN_KEEPALIVE int mu_web_skill_slot_count()
{
    return MAX_MAGIC;
}

// The skill number in a slot, 0 when the slot is empty.
EMSCRIPTEN_KEEPALIVE int mu_web_skill_type(int slot)
{
    return static_cast<int>(SkillInSlot(slot));
}

// The skill's icon, as the HUD draws it, packed: the atlas (UI::Skills::Icon::Atlas: 1 newui_skill, 2 newui_skill2,
// 3 newui_skill3, 4 newui_command, 5 new_Master_Icon) times 65536, plus its column times 256, plus its row. Every cell
// is 20x28 pixels. 0 without an icon.
EMSCRIPTEN_KEEPALIVE int mu_web_skill_icon(int slot)
{
    const ActionSkillType skill = SkillInSlot(slot);
    if (skill == AT_SKILL_UNDEFINED)
    {
        return 0;
    }
    const UI::Skills::Icon::SkillIcon icon = UI::Skills::Icon::ResolveRowIcon(skill, g_SkillDatabase.Get(skill));
    if (icon.atlas == UI::Skills::Icon::Atlas::None)
    {
        return 0;
    }
    return static_cast<int>(icon.atlas) * 65536 + icon.column * 256 + icon.row;
}

// One character (a Unicode code point) of the skill's name, 0 past its end.
EMSCRIPTEN_KEEPALIVE int mu_web_skill_name_char(int slot, int position)
{
    const ActionSkillType skill = SkillInSlot(slot);
    if (skill == AT_SKILL_UNDEFINED || position < 0 || position >= MAX_SKILL_NAME)
    {
        return 0;
    }
    return static_cast<int>(g_SkillDatabase.Get(skill).Name[position]);
}

// How much of the skill's cooldown is left, in thousandths: 0 when it can be cast.
EMSCRIPTEN_KEEPALIVE int mu_web_skill_cooldown(int slot)
{
    const ActionSkillType skill = SkillInSlot(slot);
    if (skill == AT_SKILL_UNDEFINED)
    {
        return 0;
    }
    const int left = CharacterAttribute->SkillDelay[slot];
    const int full = g_SkillDatabase.Get(skill).Delay;
    if (left <= 0 || full <= 0)
    {
        return 0;
    }
    return std::min(1000, left * 1000 / full);
}

// The skill slot bound to the game's hotkey (0-9, the digit keys), -1 when it has none.
EMSCRIPTEN_KEEPALIVE int mu_web_hotkey_skill(int hotkey)
{
    auto* skillList = g_pSkillList;
    if (skillList == nullptr || hotkey < 0 || hotkey >= GameLogic::Skills::HotkeyConfiguration::HotkeyCount)
    {
        return -1;
    }
    const int slot = skillList->GetHotKey(hotkey);
    return SkillInSlot(slot) == AT_SKILL_UNDEFINED ? -1 : slot;
}

// The slot of the hero's current skill, -1 without a hero or a skill.
EMSCRIPTEN_KEEPALIVE int mu_web_current_skill()
{
    if (Hero == nullptr || SkillInSlot(Hero->CurrentSkill) == AT_SKILL_UNDEFINED)
    {
        return -1;
    }
    return Hero->CurrentSkill;
}

// Makes the skill in the slot the hero's current one, as a click on it in the skill list does. 0 for an empty slot.
EMSCRIPTEN_KEEPALIVE int mu_web_select_skill(int slot)
{
    if (Hero == nullptr || SceneFlag != MAIN_SCENE || SkillInSlot(slot) == AT_SKILL_UNDEFINED)
    {
        return 0;
    }
    Hero->CurrentSkill = static_cast<BYTE>(slot);
    return 1;
}

// Holds (1) or lets go of (0) the current skill: cast on the selected or the nearest monster while held.
EMSCRIPTEN_KEEPALIVE void mu_web_set_skill_held(int held)
{
    GameLogic::Automation::TouchCombat::SetSkillHeld(held != 0);
}

// Holds (1) or lets go of (0) the plain attack on the selected or the nearest monster.
EMSCRIPTEN_KEEPALIVE void mu_web_set_attack_held(int held)
{
    GameLogic::Automation::TouchCombat::SetBasicAttackHeld(held != 0);
}

// The page's joystick: its direction on the screen in thousandths, x to the right and y down; (0, 0) lets go and
// stops the hero where it stands (GameLogic/Automation/TouchWalk.h).
EMSCRIPTEN_KEEPALIVE void mu_web_pad_direction(int x, int y)
{
    GameLogic::Automation::TouchWalk::SetDirection(static_cast<float>(x) / 1000.f, static_cast<float>(y) / 1000.f);
}

// Stops the hero where it stands.
EMSCRIPTEN_KEEPALIVE void mu_web_stop_walk()
{
    GameLogic::Automation::TouchWalk::StopHero();
}
}
