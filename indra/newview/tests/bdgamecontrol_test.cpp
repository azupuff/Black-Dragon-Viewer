// Runs against the real controller engine and SDL3, without logging in.
#include "linden_common.h"
#include "llgamecontrol.h"
#include "llsdl.h"
#include "llcontrol.h"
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

int main(int argc, char** argv)
{
    CHECK(argc==2);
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
    // Same shape as the compact Avatar settings saved by Preferences.
    // Existing, previously unbound actions must survive defaults expansion.
    auto original = GC::getSettingsAsLLSD();
    CHECK(GC::getEditMode()==GC::CONTROL_MODE_AVATAR);
    GC::setEditMode(GC::CONTROL_MODE_CURSOR);
    CHECK(GC::getAgentControlMode()==GC::CONTROL_MODE_AVATAR);
    GC::updateModeMapping("Avatar","Buttons","Advance forward","BUTTON_NONE");
    GC::updateModeMapping("Avatar","Buttons","Advance back","BUTTON_NONE");
    GC::updateModeMapping("Avatar","Buttons","Fly up","BUTTON_DPAD_UP");
    GC::updateModeMapping("Avatar","Buttons","Fly down","BUTTON_DPAD_DOWN");
    GC::updateModeMapping("Avatar","Buttons","Toggle speak","BUTTON_NORTH");
    GC::setSpeedFactor("Avatar",1.25f);
    auto checkBindings = [&] {
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_UP, true));
        auto up = frame();
        CHECK(up.mTakeOff && (up.mControlFlags & AGENT_CONTROL_UP_POS));
        CHECK(!(up.mControlFlags & AGENT_CONTROL_AT_POS));
        CHECK(GC::getActiveInputChannel().getRemoteName()=="BUTTON_DPAD_UP");
        CHECK(!frame().mTakeOff);
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_UP, false));
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true));
        auto down = frame();
        CHECK(down.mDescend && (down.mControlFlags & AGENT_CONTROL_UP_NEG));
        CHECK(!(down.mControlFlags & AGENT_CONTROL_AT_NEG));
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_DPAD_DOWN, false));
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true));
        // Checks the bit only. No avatar, voice system or microphone in this test.
        CHECK(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_SPEAK);
        CHECK(!(frame().mMiscActionBits & GC::AVATAR_ACTION_TOGGLE_SPEAK));
        CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, false));
        frame();
    };
    checkBindings();
    GC::applySettingsFromLLSD(GC::getSettingsAsLLSD());
    GC::saveToSettings();
    checkBindings();
    // Use the viewer's real persisted LLSD control and settings-file format.
    LLControlGroup writing("TestControllerSave");
    writing.declareLLSD("GameControl", LLSD::emptyMap(), "Controller mappings");
    writing.setLLSD("GameControl",saved["GameControl"]);
    CHECK(writing.saveToFile(argv[1],true)==1);
    LLControlGroup reading("TestControllerLoad");
    reading.declareLLSD("GameControl", LLSD::emptyMap(), "Controller mappings");
    CHECK(reading.loadFromFile(argv[1])==1);
    saved["GameControl"]=reading.getLLSD("GameControl");
    GC::initByDefault();
    GC::loadFromSettings();
    checkBindings();
    CHECK(GC::getSpeedFactor("Avatar") == 1.25f);
    GC::setAgentControlMode(GC::CONTROL_MODE_CAPTIVE);
    CHECK(GC::getEditMode()==GC::CONTROL_MODE_CURSOR);
    GC::setAgentControlMode(GC::CONTROL_MODE_AVATAR);
    checkBindings();
    auto tilt = [&](int x,int y,bool moving,bool run,bool previous=false) {
        CHECK(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTY,-y));
        CHECK(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTX,x));
        auto result=frame();
        auto preview=GC::previewStick("Avatar",previous);
        CHECK(preview.running==run && preview.moving==moving);
        CHECK(result.mIsRunning==run);
        CHECK(bool(result.mControlFlags & (AGENT_CONTROL_AT_POS|AGENT_CONTROL_LEFT_NEG))==moving);
    };
    tilt(0,2900,false,false);
    tilt(0,4300,true,false);
    tilt(0,16384,true,false);
    tilt(0,30000,true,false);
    tilt(0,32000,true,true);
    tilt(0,30200,true,true,true);
    tilt(0,28700,true,false,true);
    tilt(23000,23000,true,true);
    tilt(0,0,false,false,true);
    GC::setStickSettings("Avatar",{22,101});
    tilt(0,4900,false,false);
    tilt(0,32767,true,false);
    GC::setStickSettings("Avatar",{19,70});
    GC::applySettingsFromLLSD(GC::getSettingsAsLLSD());
    GC::saveToSettings();
    GC::initByDefault();
    GC::loadFromSettings();
    CHECK(GC::getStickSettings("Avatar").walk==19 && GC::getStickSettings("Avatar").run==70);
    CHECK(GC::getStickSettings("Mouselook").run==96);
    tilt(0,24000,true,true);
    tilt(0,0,false,false,true);
    GC::applySettingsFromLLSD(original);
    CHECK(GC::getEditMode()==GC::CONTROL_MODE_AVATAR);
    CHECK(GC::getStickSettings("Avatar").run==96);
    CHECK(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_DPAD_UP,true));
    CHECK(frame().mControlFlags & AGENT_CONTROL_AT_POS);
    CHECK(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_DPAD_UP,false));
    frame();
    std::cout << "Remapping, OK, reload, rollback, diagonal walking and run thresholds passed" << std::endl;

    GC::setAxisInvert("Avatar","Turn left/right", false);
    auto guid = GC::getDevices().back().getGUID();
    CHECK(guid.size() == 32);
    auto options = GC::getDevices().back().getOptions();
    // A held physical button must release its old output when remapped.
    CHECK(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,true));
    CHECK(frame().mControlFlags & AGENT_CONTROL_UP_POS);
    std::swap(options.getButtonMap()[GC::BUTTON_SOUTH],options.getButtonMap()[GC::BUTTON_EAST]);
    GC::setDeviceOptions(guid,options);
    auto remapped = frame();
    CHECK(remapped.mControlFlags & AGENT_CONTROL_UP_NEG);
    CHECK(!(remapped.mControlFlags & AGENT_CONTROL_UP_POS));
    CHECK(SDL_SetJoystickVirtualButton(joystick,SDL_GAMEPAD_BUTTON_SOUTH,false));
    CHECK(!(frame().mControlFlags & (AGENT_CONTROL_UP_NEG|AGENT_CONTROL_UP_POS)));
    CHECK(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTX,20000));
    CHECK(frame().mControlFlags & AGENT_CONTROL_LEFT_NEG);
    std::swap(options.getAxisMap()[GC::AXIS_LEFTX],options.getAxisMap()[GC::AXIS_RIGHTX]);
    GC::setDeviceOptions(guid,options);
    auto axisSwap = frame();
    CHECK(!(axisSwap.mControlFlags & AGENT_CONTROL_LEFT_NEG));
    CHECK(axisSwap.mControlFlags & (AGENT_CONTROL_YAW_NEG | AGENT_CONTROL_YAW_POS));
    CHECK(SDL_SetJoystickVirtualAxis(joystick,SDL_GAMEPAD_AXIS_LEFTX,0));
    frame();
    // Keyboard and stale world input cannot select a new controller binding.
    GC::setExternalInput(AGENT_CONTROL_UP_NEG,0,true);
    frame();
    CHECK(GC::getActiveInputChannel().isNone());
    GC::setExternalInput(0,0,false);
    GC::updateModeMapping("Avatar","Buttons","Jump","BUTTON_NORTH");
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
    CHECK(GC::getDevices().back().getOptions().getButtonMap()[GC::BUTTON_SOUTH]==GC::BUTTON_EAST);
    CHECK(GC::getDevices().back().getOptions().getAxisMap()[GC::AXIS_LEFTX]==GC::AXIS_RIGHTX);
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
