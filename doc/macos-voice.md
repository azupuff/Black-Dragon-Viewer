# Voice Safety in Mac Preview 5

Use **Preferences → Voice Safety** at the login screen or in-world. Opening this tab mutes your mic in this copy of Black Dragon. Close or mute any other apps or viewers that could broadcast you. Wear headphones.

1. Start your voice changer. Under **Input**, select the cable carrying its processed output. Virtual and aggregate inputs appear by default. If two have the same name, check their sample rates and current CoreAudio device numbers. Numbers can change after a restart. The viewer remembers the persistent device ID instead.
2. Choose your headphones under **Listen on**. This choice only affects the test. The regular voice output and **Enable Voice Chat** are under **Sound & Media**.
3. Click **Record 5 sec**. If macOS asks for microphone access, allow it only if you intend to record, then click Record again. Speak normally and watch the level meter. The test uses the first input channel. If the meter stays flat, check the routing in your changer and macOS microphone permissions.
4. Click **Listen**. Listen for both the effect and any unprocessed voice mixed underneath. If anything sounds wrong, click **Mute & lock**, correct your routing and test again.
5. Only if the sample sounds right, choose **Approve for session** and **OK**. You still need to press Speak or use your push-to-talk control. A mapped controller button can also activate Speak. The test clip is cleared on approval, when leaving the test, or on lock.

The sample stays in memory and never goes to the voice server. It checks the same input used for chat, before WebRTC gain, noise suppression, encoding and network delivery. It cannot verify what another resident hears. **A virtual input can still carry your real voice.** Black Dragon cannot detect a bypass or routing change inside the same device. Configure the changer to output silence if processing stops, remove any dry mic path and retest after changing effects.

The mic starts locked on each launch. There is no automatic fallback to the system input. Changing inputs, a device list or default input change, or a stopped capture stream requires another test. To use a physical microphone intentionally, enable **Include physical microphones** and repeat the test.

## If Speak stays unavailable

Check **Enable Voice Chat** and the nearby connection status in Voice Safety. Nearby voice needs a voice-enabled region and parcel. If the connection stalls, the viewer retries twice, after about 30 seconds and then another minute. Use **Reconnect nearby** for a manual muted retry without teleporting. It does not override parcel restrictions or interrupt a separate call. This build uses WebRTC on Mac. Legacy Vivox-only regions are unsupported.

## Testing this build

Run these from the repository root after a Mac build.

- `bash scripts/test-macos-voice.sh` exercises synthetic input, muted tests, cleanup and route changes without opening audio hardware.
- `python3 scripts/test-macos-glb.py` checks the loader's axis conversion against world transforms using the build's GLM headers.

Before relying on a new setup, test with a harmless prerecorded signal through the changer and the physical mic disconnected or muted. Test unplugging or switching inputs while locked or testing. Check that approval is revoked, that reconnecting starts muted and that returning from a teleport does not transmit automatically. A local preview cannot establish end-to-end voice quality.
