// Runs against the real controller engine and SDL3, without logging in.
#include "linden_common.h"
#include "llgamecontrol.h"
#include "llsdl.h"
#include "llsdutil.h"
#include "llsdserialize.h"
#include <sstream>
#include "indra_constants.h"
#include "SDL3/SDL.h"
#include <iostream>
#include <cstdlib>

#define CHECK(test) do { if (!(test)) { std::cerr << "Failed: " #test << " " << SDL_GetError() << std::endl; std::exit(1); } } while (false)
using GC = LLGameControl;

static GC::AgentActions frame(bool focus = true)
{
    GC::processEvents(focus);
    GC::computeFinalState();
    return GC::computeAgentActions();
}

int main()
{
    LLSD saved = LLSD::emptyMap();
    int updates = 0;
    init_sdl("Controller test");
    GC::init("indra/newview/app_settings/gamecontrollerdb.txt",
        [&](const auto&) { return saved; },
        [&](const LLSD& value) { saved = value; }, [&] { ++updates; });
    CHECK(GC::isInitialized());
    CHECK(!GC::sendToServer());
    GC::setAgentControlMode(GC::CONTROL_MODE_AVATAR);
    frame();
    auto connected = GC::getDevices().size();
    std::cout << "Physical gamepads: " << connected << std::endl;
    for (auto& device : GC::getDevices()) std::cout << device.getName() << std::endl;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = 15;
    desc.name = "Virtual Xbox layout";
    auto id = SDL_AttachVirtualJoystick(&desc);
    CHECK(id);
    auto* joystick = SDL_OpenJoystick(id);
    CHECK(joystick);
    frame();
    CHECK(GC::getDevices().size() == connected+1);
    CHECK(GC::willControlAvatar());
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, -32000));
    CHECK(frame().mControlFlags & AGENT_CONTROL_AT_POS);
    CHECK(!(frame(false).mControlFlags & AGENT_CONTROL_AT_POS));
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, 0));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true));
    CHECK(frame().mControlFlags & AGENT_CONTROL_UP_POS);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, false));
    frame();
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true));
    CHECK(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_FLYCAM);
    CHECK(!(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_FLYCAM));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false));
    frame();
    GC::setAgentControlMode(GC::CONTROL_MODE_FLYCAM);
    GC::setFlycamEngaged(true);
    CHECK(GC::willControlFlycam());
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, -32000));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true));
    frame();
    std::vector<F32> axes;
    U32 actions, modifiers;
    GC::getFlycamInputs(axes, actions, modifiers);
    CHECK(axes.at(GC::FLYCAM_DOLLY) > 0.5f);
    CHECK(axes.at(GC::FLYCAM_ZOOM) != 0.f);
    CHECK(modifiers & GC::FLYCAM_MODIFIER_ORBIT);
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, 0));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, false));
    frame();
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true));
    CHECK(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_FLYCAM);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, false));
    GC::setFlycamEngaged(false);
    GC::setAgentControlMode(GC::CONTROL_MODE_CURSOR);
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 30000));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true));
    auto cursor = frame();
    CHECK(cursor.mMouseCursorDX > 0.5f);
    CHECK(cursor.mMouseButtonBits & GC::AVATAR_MOUSE_BUTTON_LEFT);
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 0));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, false));
    GC::setAgentControlMode(GC::CONTROL_MODE_MOUSELOOK);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_START, true));
    CHECK(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_MOUSELOOK);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_START, false));
    GC::setAgentControlMode(GC::CONTROL_MODE_CAPTIVE);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_WEST, true));
    CHECK(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_SIT);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_WEST, false));
    GC::setAgentControlMode(GC::CONTROL_MODE_AVATAR);
    frame();
    GC::updateModeMapping("Avatar","Buttons","Jump","BUTTON_NORTH");
    GC::setAxisInvert("Avatar","Turn left/right", false);
    auto guid = GC::getDevices().back().getGUID();
    CHECK(guid.size() == 32);
    auto options = GC::getDevices().back().getOptions();
    options.getAxisOptions()[0].mDeadZone = 4500;
    options.getAxisOptions()[0].mOffset = 160;
    GC::setDeviceOptions(guid,options);
    GC::saveToSettings();
    std::stringstream xml;
    CHECK(LLSDSerialize::toXML(saved, xml) > 0);
    saved = LLSD();
    CHECK(LLSDSerialize::fromXML(saved, xml) > 0);
    GC::initByDefault();
    GC::loadFromSettings();
    CHECK(GC::getModeMapping("Avatar","Buttons")["Jump"].asString() == "BUTTON_NORTH");
    CHECK(!GC::getAxisInvert("Avatar","Turn left/right"));
    CHECK(GC::getDevices().back().getOptions().getAxisOptions()[0].mDeadZone == 4500);
    CHECK(GC::getDevices().back().getOptions().getAxisOptions()[0].mOffset == 160);
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true));
    CHECK(frame().mControlFlags & AGENT_CONTROL_UP_POS);
    SDL_CloseJoystick(joystick);
    CHECK(SDL_DetachVirtualJoystick(id));
    frame();
    CHECK(GC::getDevices().size() == connected && updates >= 2);
    GC::terminate();
    quit_sdl();
    std::cout << "Controller regression passed" << std::endl;
}
