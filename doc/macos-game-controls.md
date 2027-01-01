# Game Controls on Apple Silicon

Connect your controller over Bluetooth or USB and open **Preferences → Game Controls**. You can test and configure a gamepad on the login screen. The older joystick preferences are for 3D mice.

## Check the controller

1. Open **Device Options**, select the controller and move each stick. The raw and adjusted values should change. Pressing A on Xbox should change **South** to 1.
2. If the camera drifts, release both sticks and triggers, then click **Auto calibrate**. Leave the controller still while it samples the resting position. You can also adjust the dead zone, offset and inversion for each physical axis. At rest, the adjusted values should be zero.
3. In **Action Mappings**, choose the mode you want to edit. Double-click a button or axis assignment. Use the dropdown or press the button or move the axis you want to assign. Check **Mode enabled** for modes you want to use.
4. Use **Device Mappings** to correct a physical button or axis that reads as the wrong input across modes. Action assignments are shared. Hardware settings are saved by SDL device GUID, so two controllers of the same model can share a profile.
5. Click **OK** to save and close. **Action Mappings** reopens on the mode selected when you clicked **OK**. The **In world** label shows which mode is driving the controller now. **Cancel** discards edits. While configuring mappings or calibration, the controller does not drive your avatar or camera.

## Tune walking and running

Under **Action Mappings**, choose **When moving avatar**. Move the stick and watch the percentage and Rest, Walk or Run indicator. The reading uses the calibrated movement axes, including any remapping. A pressed button shows its assigned action instead. This preview does not execute the action.

- **Walk at** sets how far to push before moving. Start at 12%. Raise it if the avatar moves too easily near center.
- **Run at** defaults to 96%. Lower it to start running sooner. The far-right **Walk only** position disables automatic stick running.
- To return to walking, ease back six percentage points below the run setting. This small gap stops rapid switching around the boundary. A diagonal push can reach running speed too.
- **Turn speed** affects rotation independently. Mouselook has its own settings. Second Life uses discrete walk and run speeds.

Choose **OK** to apply and save. Mappings are separate for Avatar, Mouselook, Sitting, Mouse Cursor and FlyCam. **Fly ↑** requests takeoff where flying is allowed, then climbs while held. **Fly ↓** descends while airborne. **Toggle flight** switches between flying and walking. **Jump** keeps its usual behavior.

## Default Xbox layout

| Input | Avatar | FlyCam |
| --- | --- | --- |
| Left stick | Move forward, backward or sideways | Move the camera forward, backward or sideways |
| Right stick | Turn and look | Pan and tilt |
| Click right stick | Enter FlyCam | Return to the avatar |
| Triggers | Vertical movement while flying | Raise or lower the camera |
| A (South) | Jump | Zoom out |
| B (East) | Crouch | Unassigned |
| X (West) | Sit or stand | Unassigned |
| Y (North) | Unassigned | Zoom in |
| Right bumper | Unassigned | Hold to orbit the point in front of the camera |
| View (Select) | Toggle cursor mode | Toggle cursor mode |
| Menu (Start) | Toggle mouselook | Unassigned |

For slow camera moves, choose **When moving flycam** and drag the speed slider toward **Slow**. Enable **Allow roll** and assign roll controls if you want a tilted horizon. In cursor mode the left stick moves the pointer and the bumpers click. The default Home binding toggles voice if macOS passes it through.

## Server data

**Server Data** is off by default. Movement and photography work with it off. Enabling it allows supporting regions to receive extra controller state and movement actions for scripts, including mapped keyboard movement and cursor input. The viewer excludes GameControl settings from its settings statistics.

## Source

Adapted from the [Second Life 26.5.1 viewer](https://github.com/secondlife/viewer/tree/a29aae206ee54dc08a00a9bc03dfc5ae2294ecec). Black Dragon connects the SDL3 engine to its own avatar, camera, mouse and preferences systems. Its copy of the [SDL mapping database](https://github.com/mdqinc/SDL_GameControllerDB) uses the SDL3 macOS platform name.
