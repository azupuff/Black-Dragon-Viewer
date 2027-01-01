/**
 * @file bdgamecontrol.cpp
 * @brief Adapt Second Life gamepad actions to Black Dragon on macOS.
 *
 * $LicenseInfo:firstyear=2001&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

// Mac adapter for Second Life 26.5.1 game controls. Keep controller flycam
// separate from Black Dragon's SpaceNavigator and camera recorder.
#include "llviewerprecompiledheaders.h"
#include "bdgamecontrol.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llflycam.h"
#include "llfocusmgr.h"
#include "llgamecontrol.h"
#include "llpanelpreferencegamecontrol.h"
#include "llsdl.h"
#include "llstartup.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "llvoiceclient.h"
#include "llvoavatarself.h"
#include "llwindow.h"
#include "message.h"
#include "pipeline.h"

namespace BDGameControl
{
namespace
{
bool flycamActive = false;
bool cursorActive = false;
bool acceptingInput = false;
bool controllerRunning = false;

// Release only a temporary run we started. Keep the user's Always Run choice
// and do not touch keyboard running while the controller stays idle.
void releaseControllerRun()
{
    if (controllerRunning && gAgent.getRunning() && !gAgent.getAlwaysRun())
    {
        gAgent.clearRunning();
        if (gAgent.getRegion() && !gDisconnected) gAgent.sendWalkRun(false);
    }
    controllerRunning = false;
}
U32 previousButtons = 0;
LLFlycam cameraRig;

void resetMode()
{
    if (flycamActive)
    {
        if (gViewerWindow && gViewerWindow->getCursorHidden()) gViewerWindow->showCursor();
        flycamActive = false;
        gAgentCamera.changeCameraToDefault();
    }
    cursorActive = false;
}

void toggleFlycam()
{
    if (flycamActive)
    {
        resetMode();
        return;
    }
    if (!LLGameControl::isModeEnabled("FlyCam")) return;
    if (gAgentCamera.cameraMouselook()) gAgentCamera.changeCameraToDefault();
    LLViewerCamera* camera = LLViewerCamera::getInstance();
    cameraRig = LLFlycam();
    cameraRig.setTransform(gAgent.getPosGlobalFromAgent(camera->getOrigin()), camera->getQuaternion());
    cameraRig.setView(camera->getView());
    flycamActive = true;
}

LLViewerObject* find_nearby_seat()
{
    if (!isAgentAvatarValid())
    {
        return NULL;
    }

    constexpr F32 SEAT_SEARCH_RANGE_HEIGHTS = 2.f;
    const F32 max_dist = SEAT_SEARCH_RANGE_HEIGHTS * gAgentAvatarp->mBodySize.mV[VZ];
    const LLVector3 agent_pos = gAgentAvatarp->getPositionAgent();

    LLViewerObject* nearest_seat = NULL;
    F32 nearest_dist_squared = max_dist * max_dist;

    S32 num_objects = gObjectList.getNumObjects();
    for (S32 i = 0; i < num_objects; ++i)
    {
        LLViewerObject* object = gObjectList.getObject(i);
        if (!object || object->isDead() || object->isAttachment())
        {
            continue;
        }

        if (object->getPCode() != LL_PCODE_VOLUME || object->getClickAction() != CLICK_ACTION_SIT)
        {
            continue;
        }

        F32 dist_squared = dist_vec_squared(agent_pos, object->getPositionAgent());
        if (dist_squared <= nearest_dist_squared)
        {
            nearest_seat = object;
            nearest_dist_squared = dist_squared;
        }
    }

    return nearest_seat;
}

void sendGameControlData(const LLGameControl::ServerState& state)
{
    LLMessageSystem* msg = gMessageSystem;

    msg->newMessage("GameControlData");
    msg->nextBlock("AgentData");
    msg->addUUID("AgentID", gAgentID);
    msg->addUUID("SessionID", gAgentSessionID);
    msg->addU8("Packet", LLGameControl::getNextPacketNum());
    msg->addU8("ActionMode", state.mActionMode);

    // Non-modal canonical axes/buttons: pack every available value every message,
    // whether or not it changed since the last one (no per-field diffing). Trailing
    // zero axes are truncated and the Buttons block is skipped entirely when zero --
    // the server assumes anything not packed is zero -- to save bytes.
    size_t num_axes = state.mAxes.size();
    while (num_axes > 0 && state.mAxes[num_axes - 1] == 0)
    {
        --num_axes;
    }
    for (size_t i = 0; i < num_axes; ++i)
    {
        msg->nextBlock("Axes");
        msg->addS16("Value", state.mAxes[i]);
    }
    if (state.mButtons != 0)
    {
        msg->nextBlock("Buttons");
        msg->addU32("Flags", state.mButtons);
    }

    // Modal semantic axes/buttons: same truncation policy, except the number of
    // axes considered depends on ActionMode -- see message_template.msg's
    // GameControlData doc and LLGameControl::numSemanticAxesForMode() -- since the
    // server computes its own expected axis count from the mode and zeros anything
    // not packed.
    size_t num_mode_axes = LLGameControl::numSemanticAxesForMode((LLGameControl::AgentControlMode)state.mActionMode);
    while (num_mode_axes > 0 && state.mSemanticAxes[num_mode_axes - 1] == 0)
    {
        --num_mode_axes;
    }
    for (size_t i = 0; i < num_mode_axes; ++i)
    {
        msg->nextBlock("ModeAxes");
        msg->addS16("Value", state.mSemanticAxes[i]);
    }
    if (state.mSemanticButtons != 0)
    {
        msg->nextBlock("ModeButtons");
        msg->addU32("Flags", state.mSemanticButtons);
    }

    gAgent.sendMessage();
}

void mouseButtons(U32 buttons)
{
    U32 mouse_pressed_edges  = buttons & ~previousButtons;
    U32 mouse_released_edges = ~buttons & previousButtons;
    previousButtons = buttons;

    if (mouse_pressed_edges || mouse_released_edges)
    {
        // getCurrentMouse() is in scaled UI coords, but the click handlers
        // expect raw window coords (as LLWindow delivers for a hardware click)
        // and divide by the display scale themselves, so convert back first.
        const LLVector2& display_scale = gViewerWindow->getDisplayScale();
        LLCoordGL cursor_pos = gViewerWindow->getCurrentMouse();
        LLCoordGL raw_pos(ll_round((F32)cursor_pos.mX * display_scale.mV[VX]),
                          ll_round((F32)cursor_pos.mY * display_scale.mV[VY]));

        if (mouse_pressed_edges & LLGameControl::AVATAR_MOUSE_BUTTON_LEFT)
        {
            gViewerWindow->handleMouseDown(gViewerWindow->getWindow(), raw_pos, MASK_NONE);
        }
        if (mouse_released_edges & LLGameControl::AVATAR_MOUSE_BUTTON_LEFT)
        {
            gViewerWindow->handleMouseUp(gViewerWindow->getWindow(), raw_pos, MASK_NONE);
        }
        if (mouse_pressed_edges & LLGameControl::AVATAR_MOUSE_BUTTON_RIGHT)
        {
            gViewerWindow->handleRightMouseDown(gViewerWindow->getWindow(), raw_pos, MASK_NONE);
        }
        if (mouse_released_edges & LLGameControl::AVATAR_MOUSE_BUTTON_RIGHT)
        {
            gViewerWindow->handleRightMouseUp(gViewerWindow->getWindow(), raw_pos, MASK_NONE);
        }
    }

}

void apply(const LLGameControl::AgentActions& actions, F32 dt)
{
    const U32 misc_actions = actions.mMiscActionBits;

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_FLY)
    {
        gAgent.setFlying(!gAgent.getFlying());
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_FLYCAM)
    {
        toggleFlycam();
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_SIT)
    {
        if (gAgent.isSitting())
        {
            gAgent.standUp();
        }
        else if (LLViewerObject* seat = find_nearby_seat())
        {
            handle_object_sit(seat->getID());
        }
        else
        {
            if (!gAgent.getFlying() && isAgentAvatarValid() && !gAgentAvatarp->mInAir) gAgent.sitDown();
        }
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_SPEAK)
    {
        LLVoiceClient::getInstance()->toggleUserPTTState();
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_MOUSELOOK)
    {
        // Mirrors LLViewMouselook's "View.Mouselook" toggle.
        if (!gAgentCamera.cameraMouselook())
        {
            gAgentCamera.changeCameraToMouselook();
        }
        else
        {
            gAgentCamera.changeCameraToDefault();
        }
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_TOGGLE_MOUSE_CURSOR)
    {
        cursorActive = !cursorActive;
    }

    if (misc_actions & LLGameControl::AVATAR_ACTION_ESCAPE)
    {
        resetMode();
        gAgentCamera.changeCameraToDefault();
    }

    // CONTROL_MODE_CURSOR: drive the actual on-screen cursor from
    // actions.mMouseCursorDX/DY (the analog deflection of whatever's bound to "Mouse
    // left/right"/"Mouse up/down") BEFORE the click dispatch below, so a synthesized
    // click lands wherever the stick just moved the cursor to, in the same frame.
    if (cursorActive && (actions.mMouseCursorDX != 0.f || actions.mMouseCursorDY != 0.f))
    {
        LLCoordGL cursor = gViewerWindow->getCurrentMouse();
        cursor.mX = llclamp(cursor.mX + ll_round(actions.mMouseCursorDX * 1200.f * dt), 0, gViewerWindow->getWindowWidthScaled());
        cursor.mY = llclamp(cursor.mY - ll_round(actions.mMouseCursorDY * 1200.f * dt), 0, gViewerWindow->getWindowHeightScaled());
        LLUI::getInstance()->setMousePositionScreen(cursor.mX, cursor.mY);
        gViewerWindow->saveLastMouse(cursor);
    }
    mouseButtons(actions.mMouseButtonBits);
    if (flycamActive)
    {
        releaseControllerRun();
        return;
    }

    // actions.mIsRunning is derived purely from how hard the controller's own
    // movement axes are pushed (see computeAgentActions()'s analog hysteresis).
    // Only let it drive the agent's running state while the controller is
    // actually supplying movement this frame -- otherwise an idle-but-connected
    // controller would fight the keyboard (e.g. clobbering double-tap-to-run)
    // every frame even though the player is moving with the keyboard instead.
    constexpr U32 CONTROLLER_MOVEMENT_FLAGS = AGENT_CONTROL_AT_POS | AGENT_CONTROL_AT_NEG
                                             | AGENT_CONTROL_LEFT_POS | AGENT_CONTROL_LEFT_NEG;
    if (!(actions.mControlFlags & CONTROLLER_MOVEMENT_FLAGS))
        releaseControllerRun();
    else if (actions.mIsRunning != gAgent.getRunning())
    {
        if (actions.mIsRunning)
        {
            gAgent.setRunning();
        }
        else
        {
            gAgent.clearRunning();
        }
        controllerRunning = actions.mIsRunning;
        gAgent.sendWalkRun(actions.mIsRunning);
    }

    const U32 flags = actions.mControlFlags;
    const U64 now = LLFrameTimer::getTotalTime();
    const S32 frame_count = LLFrameTimer::getFrameCount();
    static bool mToggleRun = true;
    S32 direction = (S32)(flags & AGENT_CONTROL_AT_POS)
        - (S32)((flags & AGENT_CONTROL_AT_NEG) >> 1);
    if (direction != 0)
    {
        gAgent.moveAt(direction);
    }

    static U32 last_non_fly_frame = 0;
    static U64 last_non_fly_time = 0;
    direction = (S32)(flags & AGENT_CONTROL_UP_POS)
        - (S32)((flags & AGENT_CONTROL_UP_NEG) >> 1);
    // The dedicated Fly up binding requests takeoff even when holding
    // Jump to fly is disabled. setFlying enforces parcel permissions.
    if (direction > 0 && actions.mTakeOff && !gAgent.getFlying() && !gAgent.upGrabbed())
        gAgent.setFlying(true);
    if (direction < 0 && actions.mDescend && !gAgent.getFlying())
        direction = 0;
    if (direction != 0)
    {
        // HACK: this auto-fly logic based on original code still extant in llviewerinput.cpp::agent_jump()
        // but has been cleaned up.
        // TODO?: DRY this logic
        if (direction > 0)
        {
            if (!gAgent.getFlying()
                && !gAgent.upGrabbed()
                && gSavedSettings.getBOOL("AutomaticFly"))
            {
                constexpr F32 FLY_TIME = 0.5f;
                constexpr U32 FLY_FRAMES = 4;
                F32 delta_time = (F32)(now - last_non_fly_time) / (F32)(USEC_PER_SEC);
                U32 delta_frames = frame_count - last_non_fly_frame;
                if( delta_time > FLY_TIME
                    && delta_frames > FLY_FRAMES)
                {
                    gAgent.setFlying(TRUE);
                }
            }
        }
        else
        {
            last_non_fly_frame = frame_count;
            last_non_fly_time = now;
        }

        gAgent.moveUp(direction);
    }
    else if (!gAgent.getFlying())
    {
        last_non_fly_frame = frame_count;
        last_non_fly_time = now;
    }

    direction = (S32)(flags & AGENT_CONTROL_LEFT_POS)
        - (S32)((flags & AGENT_CONTROL_LEFT_NEG) >> 1);
    if (direction != 0)
    {
        gAgent.moveLeft(direction);
    }

    direction = (S32)(flags & AGENT_CONTROL_YAW_POS)
        - (S32)((flags & AGENT_CONTROL_YAW_NEG) >> 1);
    // The "Slow".."Fast" preferences slider scales Mouselook's turn/look speed
    // and Avatar's turn speed.
    F32 turn_speed_factor = 1.0f;
    F32 look_speed_factor = 1.0f;
    LLGameControl::AgentControlMode control_mode = LLGameControl::getAgentControlMode();
    if (control_mode == LLGameControl::CONTROL_MODE_MOUSELOOK)
    {
        turn_speed_factor = LLGameControl::getSpeedFactor(LLGameControl::getModeName(control_mode));
        look_speed_factor = turn_speed_factor;
    }
    else if (control_mode == LLGameControl::CONTROL_MODE_AVATAR)
    {
        turn_speed_factor = LLGameControl::getSpeedFactor(LLGameControl::getModeName(control_mode));
    }

    if (direction != 0)
    {
        F32 sign = (direction < 0 ? -1.0f : 1.0f);
        // actions.mYawAmplitude is the analog stick deflection ([-1, 1]) that
        // set this flag; use its magnitude to modulate turn speed instead of
        // always snapping to full rate
        gAgent.moveYaw(sign * fabs(actions.mYawAmplitude) * turn_speed_factor);
    }

    {
        F32 pitch_sign = ((flags & AGENT_CONTROL_PITCH_POS) > 0 ? 1.0f : 0.0f)
            - ((flags & AGENT_CONTROL_PITCH_NEG) > 0 ? 1.0f : 0.0f);
        // Same analog modulation as yaw above, via actions.mPitchAmplitude.
        if (pitch_sign != 0.f) gAgent.movePitch(pitch_sign * fabs(actions.mPitchAmplitude) * look_speed_factor);
    }

    // actions.mZoomAmplitude ([-1, 1], from "Zoom +/-"/"Zoom +"/"Zoom -") drives the
    // camera's field-of-view zoom. Positive amplitude zooms in (narrows the FOV);
    if (actions.mZoomAmplitude != 0.f)
    {
        constexpr F32 FOV_ZOOM_RATE = 1.2f;
        F32 fov_scale = powf(FOV_ZOOM_RATE, -actions.mZoomAmplitude * dt);
        LLViewerCamera* camera = LLViewerCamera::getInstance();
        camera->setDefaultFOV(camera->getDefaultFOV() * fov_scale);
        gSavedSettings.setF32("CameraAngle", camera->getView());
    }

    // actions.mScrollAmplitude ([-1, 1], from "Scroll +/-"/"Scroll +"/"Scroll -")
    // moves the camera toward/away from the avatar the same way the mousewheel does,
    // so the third-person/follow-cam distance persists once the avatar moves (unlike
    // the keyboard's camera in/out keys, which unlock the view from the avatar).
    // Positive amplitude scrolls in (camera moves closer); scrollCamera()'s clicks
    // are positive-out like the mousewheel's.
    if (actions.mScrollAmplitude != 0.f)
    {
        constexpr F32 SCROLL_CLICKS_PER_SECOND = 8.f;
        static F32 accumulated = 0.f;
        accumulated -= actions.mScrollAmplitude * SCROLL_CLICKS_PER_SECOND * dt;
        S32 clicks = (S32)accumulated;
        if (clicks) gAgentCamera.handleScrollWheel(clicks);
        accumulated -= clicks;
    }

    if (flags & AGENT_CONTROL_STOP)
    {
        gAgent.setControlFlags(AGENT_CONTROL_STOP);
    }

    // HACK: AGENT_CONTROL_NUDGE_AT_POS is used to toggle running
    if ((flags & AGENT_CONTROL_NUDGE_AT_POS) > 0)
    {
        if (mToggleRun)
        {
            if (gAgent.getRunning())
            {
                gAgent.clearRunning();
                gAgent.sendWalkRun(false);
            }
            else
            {
                gAgent.setRunning();
                gAgent.sendWalkRun(true);
            }
        }
        mToggleRun = false;
    }
    else
    {
        mToggleRun = true;
    }

    if ((flags & AGENT_CONTROL_SIT_ON_GROUND) > 0
        && isAgentAvatarValid() && !gAgent.isSitting() && !gAgent.getFlying() && !gAgentAvatarp->mInAir)
    {
        // "Sit": only sit if currently standing; a no-op otherwise
        // (already sitting, flying, or airborne).
        gAgent.sitDown();
    }
    else if ((flags & AGENT_CONTROL_STAND_UP) > 0 && gAgent.isSitting())
    {
        // "Stand up": only stand if currently sitting.
        gAgent.standUp();
    }
}
} // namespace

void init()
{
    init_sdl("Black Dragon");
    LLGameControl::init(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "gamecontrollerdb.txt"),
        [](const std::vector<std::string>& keys) -> LLSD
        {
            LLSD result = LLSD::emptyMap();
            for (const std::string& key : keys)
            {
                if (gSavedSettings.controlExists(key))
                {
                    result[key] = gSavedSettings.getLLSD(key);
                }
            }
            return result;
        },
        [](const LLSD& key_values)
        {
            for (auto it = key_values.beginMap(); it != key_values.endMap(); ++it)
            {
                if (gSavedSettings.controlExists(it->first))
                {
                    gSavedSettings.setLLSD(it->first, it->second);
                }
            }
        },
        []() { LLPanelPreferenceGameControl::updateDeviceList(); });
}

void shutdown()
{
    if (LLGameControl::isInitialized()) LLGameControl::terminate();
    quit_sdl();
}

void poll()
{
    bool focused = !gDisconnected && gFocusMgr.getAppHasFocus() && gViewerWindow->getActive()
        && !gViewerWindow->getWindow()->getMinimized() && !gViewerWindow->getShowProgress();
    acceptingInput = focused && LLStartUp::getStartupState() == STATE_STARTED && !LLAppViewer::instance()->logoutRequestSent();
    bool configuring = LLPanelPreferenceGameControl::isConfiguring();
    static bool wasConfiguring = false;
    // A button used to test a mapping (especially Speak) is never a command
    // on the first frame back in-world. Require a fresh press.
    if (wasConfiguring && !configuring) LLGameControl::clearAllStates();
    wasConfiguring = configuring;
    LLGameControl::processEvents(focused && (acceptingInput || configuring));
    if (focused && configuring)
    {
        // Keep the meter and button preview live without dispatching actions.
        if (LLPanelPreferenceGameControl::isWaitingForInputChannel())
            LLPanelPreferenceGameControl::applyGameControlInput();
        else
            LLGameControl::computeFinalState();
    }
    acceptingInput = acceptingInput && !configuring;
    if (!acceptingInput || !LLGameControl::isEnabled())
    {
        releaseControllerRun();
        if (previousButtons) mouseButtons(0);
        if (!LLGameControl::isEnabled() || gDisconnected) resetMode();
    }
}

void update(F32 dt)
{
    if (!LLGameControl::isInitialized()) return;
    if (flycamActive && !LLGameControl::isModeEnabled("FlyCam")) resetMode();
    if (cursorActive && !LLGameControl::isModeEnabled("Cursor")) cursorActive = false;
    auto mode = cursorActive ? LLGameControl::CONTROL_MODE_CURSOR
              : flycamActive ? LLGameControl::CONTROL_MODE_FLYCAM
              : gAgentCamera.cameraMouselook() ? LLGameControl::CONTROL_MODE_MOUSELOOK
              : gAgent.isSitting() ? LLGameControl::CONTROL_MODE_CAPTIVE
              : LLGameControl::CONTROL_MODE_AVATAR;
    if (flycamActive)
    {
        bool hide = !cursorActive && acceptingInput && LLGameControl::isFlycamHideCursorEnabled()
            && LLUI::getInstance()->getMouseIdleTime() >= 5.f;
        if (hide != gViewerWindow->getCursorHidden())
        {
            if (hide) gViewerWindow->hideCursor();
            else gViewerWindow->showCursor();
        }
    }
    LLGameControl::setFlycamEngaged(flycamActive);
    LLGameControl::setAgentControlMode(mode);
    // Release the previous input once on focus loss, disconnect or entering
    // setup. Never forward the inputs being sampled for calibration.
    static U64 sentRegion = 0;
    LLViewerRegion* region = gAgent.getRegion();
    if (!acceptingInput || !LLGameControl::isEnabled() || !LLGameControl::sendToServer())
    {
        if (sentRegion && region && sentRegion == region->getHandle() && LLGameControl::sendToServer())
        {
            LLGameControl::ServerState released;
            released.mActionMode = mode;
            sendGameControlData(released);
        }
        sentRegion = 0;
    }
    if (!acceptingInput || !LLGameControl::isEnabled()) return;
    LLGameControl::setExternalInput(gAgent.getControlFlags(), 0, gAgent.getRunning());
    if (cursorActive)
    {
        auto pos = gViewerWindow->getCurrentMouse();
        S32 w = gViewerWindow->getWindowWidthScaled(), h = gViewerWindow->getWindowHeightScaled();
        LLGameControl::setMouseCursorPosition(llclamp(pos.mX,0,w), llclamp(h-pos.mY,0,h), w,h);
        LLGameControl::setMouseCursorButtons(gViewerWindow->getLeftMouseDown(),gViewerWindow->getRightMouseDown());
    }
    if (LLGameControl::computeFinalStateAndCheckForChanges() && region)
    {
        LLSD features;
        region->getSimulatorFeatures(features);
        if (features["GameControlEnabled"].asBoolean())
        {
            sendGameControlData(LLGameControl::getServerState());
            sentRegion = region->getHandle();
            LLPanelPreferenceGameControl::updateDataOutput();
        }
        LLGameControl::updateResendPeriod();
    }
    if (LLGameControl::willControlAvatar() || LLGameControl::willControlFlycam())
        apply(LLGameControl::computeAgentActions(), llclamp(dt,0.f,.1f));
    else
    {
        releaseControllerRun();
        if (previousButtons) mouseButtons(0);
    }
}

bool usingFlycam() { return flycamActive; }

void updateFlycam(F32 delta_time)
{
    // Note: flycam_inputs arrive in range [-1,1]
    if (!acceptingInput || LLPanelPreferenceGameControl::isWaitingForInputChannel()) return;
    delta_time = llclamp(delta_time,0.f,.1f);
    std::vector<F32> flycam_inputs;
    U32 flycam_misc_actions = 0;
    U32 flycam_modifiers = 0;
    LLGameControl::getFlycamInputs(flycam_inputs, flycam_misc_actions, flycam_modifiers);

    // The channel order is defined by LLGameControl::FlycamChannel.

    // Defensive: getFlycamInputs() should return one value per channel.
    if ((S32)flycam_inputs.size() < LLGameControl::FLYCAM_NUM_CHANNELS)
    {
        return;
    }

    if (flycam_misc_actions & LLGameControl::FLYCAM_ACTION_ESCAPE)
    {
        // Bail out of FlyCam mode immediately; no point applying this frame's
        // (about to be abandoned) flycam deltas below.
        resetMode();
        return;
    }

    if (LLGameControl::isFlycamRollAllowed()
        && ((flycam_misc_actions & LLGameControl::FLYCAM_ACTION_UNROLL)))
    {
        // Re-orient the flycam in place: keep its current position and
        // forward (local X) axis unchanged, but unroll it so its local vertical
        // axis lies on the plane defined by forward axis and world-up, with positive
        // dot-product with world-up.
        // cameraRig.startReset() smoothly lerps into this transform (see
        // LLFlycam::integrate()); flycam input has no effect until the lerp
        // completes.
        constexpr F32 FLYCAM_UNROLL_DURATION = 1.0f; // seconds; may be tuned later

        LLVector3d current_position;
        LLQuaternion current_rotation;
        cameraRig.getTransform(current_position, current_rotation);

        LLMatrix3 level(current_rotation);
        LLVector3 forward(level.getFwdRow());
        forward.normVec();

        LLVector3 world_up = LLVector3::z_axis;
        LLVector3 new_up = world_up - (world_up * forward) * forward;
        constexpr F32 MIN_UNROLL_SIN = 0.01f; // ~0.6 degrees off vertical
        if (new_up.lengthSquared() > MIN_UNROLL_SIN * MIN_UNROLL_SIN)
        {
            new_up.normVec();
            // Right-handed (forward, left, up) basis, per
            // LLMatrix3::orthogonalize()'s up = forward % left: up % forward == left.
            LLVector3 new_left = new_up % forward;
            level.setRows(forward, new_left, new_up);
            level.orthogonalize(); // numerical cleanup only; rows are already orthonormal by construction

            cameraRig.startReset(current_position, LLQuaternion(level), FLYCAM_UNROLL_DURATION);
        }
    }

    // Orbit modifier: while held, Truck stops meaning strafe and instead adds
    // into Pan's yaw (both sweep the camera left/right around the focal
    // point), and Dolly stops meaning advance and instead adjusts the radius
    // (see LLFlycam::setOrbitRadialRate()/integrate()).  Tilt, Roll, Boom,
    // and Zoom keep their normal meaning either way: Tilt already rotates the
    // camera about its own local left axis, which is exactly what swings it
    // up/down around the focal point once position is derived from
    // orientation; Roll still passes straight through (it just changes which
    // region-frame axis Tilt's local axis happens to be next frame).
    bool flycam_orbit_held = (flycam_modifiers & LLGameControl::FLYCAM_MODIFIER_ORBIT) != 0;
    constexpr F32 FLYCAM_ORBIT_DEFAULT_FOCAL_DISTANCE = 20.0f; // meters; hard-coded for now, may be tuned later
    constexpr F32 FLYCAM_ORBIT_MAX_TRACE_DISTANCE = 512.0f; // meters; matches the general world-raycast convention used elsewhere (e.g. LLViewerWindow::cursorIntersect)
    F32 flycam_orbit_focal_distance = FLYCAM_ORBIT_DEFAULT_FOCAL_DISTANCE;
    if (flycam_orbit_held && !cameraRig.isOrbitEngaged())
    {
        // Rising edge: ray-trace forward from the flycam to see what it's
        // pointing at, so Orbit pivots around that instead of an arbitrary
        // fixed distance whenever there's something in view; falls back to
        // the default distance if nothing is hit within range.
        LLVector3d camera_pos_global;
        LLQuaternion camera_rot;
        cameraRig.getTransform(camera_pos_global, camera_rot);
        LLVector3 camera_pos = gAgent.getPosAgentFromGlobal(camera_pos_global);
        LLVector3 forward(LLMatrix3(camera_rot).getFwdRow());
        LLVector3 trace_end = camera_pos + forward * FLYCAM_ORBIT_MAX_TRACE_DISTANCE;

        LLVector4a start, end;
        start.load3(camera_pos.mV);
        end.load3(trace_end.mV);

        LLVector4a intersection;
        S32 face_hit = -1;
        LLViewerObject* hit_object = gPipeline.lineSegmentIntersectInWorld(
            start, end,
            /*pick_transparent=*/ false,
            /*pick_rigged=*/ true,
            /*pick_unselectable=*/ true,
            /*pick_reflection_probe=*/ false,
            &face_hit, nullptr, nullptr,
            &intersection);
        if (hit_object)
        {
            LLVector3 hit_pos;
            hit_pos.set(intersection.getF32ptr());
            flycam_orbit_focal_distance = (hit_pos - camera_pos).length();
        }
    }
    cameraRig.setOrbitEngaged(flycam_orbit_held, flycam_orbit_focal_distance);

    F32 yaw_input = flycam_inputs[LLGameControl::FLYCAM_PAN];
    F32 truck_input = flycam_inputs[LLGameControl::FLYCAM_TRUCK];
    F32 dolly_input = flycam_inputs[LLGameControl::FLYCAM_DOLLY];
    if (flycam_orbit_held)
    {
        // Truck/Dolly are negated here (Pan/Tilt/Roll/Boom/Zoom are not) --
        // determined empirically to match the expected orbit sweep/radial
        // directions.
        truck_input = -truck_input;
        dolly_input = -dolly_input;
        yaw_input = llclamp(yaw_input + truck_input, -1.f, 1.f);
        truck_input = 0.f;
        cameraRig.setOrbitRadialRate(dolly_input);
        dolly_input = 0.f;
    }
    else
    {
        cameraRig.setOrbitRadialRate(0.f);
    }

    // Must precede setLinearVelocity()/setPitchRate()/setYawRate()/setRollRate():
    // those setters apply mSpeedFactor/mAllowRoll immediately rather than at
    // integrate() time.
    cameraRig.setSpeedFactor(LLGameControl::getSpeedFactor(LLGameControl::getModeName(LLGameControl::CONTROL_MODE_FLYCAM)));
    cameraRig.setAllowRoll(LLGameControl::isFlycamRollAllowed());

    LLVector3 linear_velocity(dolly_input, truck_input, flycam_inputs[LLGameControl::FLYCAM_BOOM]);
    constexpr F32 MAX_FLYCAM_SPEED = 10.0f;
    cameraRig.setLinearVelocity(MAX_FLYCAM_SPEED * linear_velocity);

    cameraRig.setPitchRate(flycam_inputs[LLGameControl::FLYCAM_TILT]);
    cameraRig.setYawRate(yaw_input);
    cameraRig.setRollRate(flycam_inputs[LLGameControl::FLYCAM_ROLL]);
    cameraRig.setZoomRate(flycam_inputs[LLGameControl::FLYCAM_ZOOM]);

    cameraRig.integrate(delta_time);

    LLVector3d pos_global;
    LLQuaternion rot;
    cameraRig.getTransform(pos_global, rot);
    LLVector3 pos = gAgent.getPosAgentFromGlobal(pos_global);
    LLMatrix3 mat(rot);
    LLViewerCamera::getInstance()->setOrigin(pos);
    LLViewerCamera::getInstance()->mXAxis = LLVector3(mat.mMatrix[0]);
    LLViewerCamera::getInstance()->mYAxis = LLVector3(mat.mMatrix[1]);
    LLViewerCamera::getInstance()->mZAxis = LLVector3(mat.mMatrix[2]);

    LLViewerCamera::getInstance()->setView(cameraRig.getView());

}
} // namespace BDGameControl
