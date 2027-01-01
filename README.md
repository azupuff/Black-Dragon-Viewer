<p align="center">
  <img src="indra/newview/skins/default/textures/icons/bd_presence.png" width="88" height="88" alt="Black Dragon app icon">
</p>

# Black Dragon Viewer for macOS

A native **Apple Silicon** build of Black Dragon for Second Life photography, posing and exploring. [azupuff](https://github.com/azupuff) maintains this unofficial Mac fork independently of [NiranV’s original viewer](https://github.com/NiranV/Black-Dragon-Viewer).

**[Download Mac Preview 5 for Apple Silicon (DMG, 382 MiB)][dmg]**

Black Dragon 5.6.4 · [Preview 5 release notes][preview] · [SHA-256 checksum][checksum] · [All Mac releases][releases]

This preview is for M-series Macs. Preview 5 was built on an M4 Pro running macOS 27.3. The viewer, browser, media and audio components run natively on arm64. The app includes native Mac menus and Command-key shortcuts.

## Install or update

1. [Download the DMG][dmg] and quit any running copy of Black Dragon.
2. Open the disk image and drag **Black Dragon** to **Applications**. If you’re updating, choose **Replace** when prompted.
3. Eject the disk image and open **Black Dragon** from **Applications**.

This preview is ad hoc signed and has no Apple notarization. If macOS can’t verify the developer, first check the download and make sure you trust the source. You can then look for **Open Anyway** under **System Settings → Privacy & Security** after trying to open the app. Stop if macOS reports malware or a damaged app. See [Apple’s guide to opening Mac apps safely](https://support.apple.com/en-us/102445).

<details>
<summary>Verify the download in Terminal</summary>

Run this command if you saved the DMG in Downloads. Compare the result with the [published SHA-256 checksum][checksum] and discard the file if they differ.

```sh
shasum -a 256 ~/Downloads/Black-Dragon-5.6.4-macOS-arm64-5.dmg
```

</details>

## Mac features

[Photography and FlyCam](#photography-and-flycam) · [Game Controls](#game-controls) · [Voice Safety](#voice-safety) · [Discord](#discord-rich-presence) · [Mesh imports and stability](#mesh-imports-and-stability)

### Photography and FlyCam

Press **Command–Shift–S** in-world to open **Snapshot**. Check the composition in the enlarged preview, then choose **Save to Disk → PNG (Lossless)**. You can leave the interface and HUDs out of the shot.

The Mac port includes Black Dragon’s camera presets and Poser, plus fixes for anti-aliasing and volumetric lighting.

With the default Xbox layout, **click the right stick** to enter or leave FlyCam. Hold the right bumper to orbit, use the triggers to change height and press **Y** or **A** to zoom in or out.

### Game Controls

Connect an Xbox or compatible gamepad over Bluetooth or USB. You can test it before signing in under **Preferences → Game Controls**.

- **Device Options** shows live inputs. Rest the sticks and triggers, then click **Auto calibrate**. Adjust dead zones and inversion for each axis.
- **Action Mappings** saves separate layouts for avatar movement, Mouselook, sitting, mouse cursor and FlyCam. Press a button to preview its action. Click **OK** to save. The editor remembers your last mode and shows which mode is active in-world.
- **When moving avatar** shows live stick travel and **Rest**, **Walk** or **Run**. Walking starts at 12% and running at 96% by default. Adjust both thresholds, choose **Walk only**, or tune turn speed independently.

You can also remap physical inputs per device and assign **Fly up**, **Fly down** or **Toggle flight**. Extra controller data sharing with regions is off by default. [Controller setup, flight controls and full Xbox layout](doc/macos-game-controls.md)

### Voice Safety

**Your microphone starts locked on every launch.** Open **Preferences → Voice Safety** to test your input privately, even at the login screen.

1. Select your input and headphones. Virtual inputs appear by default. Enable **Include physical microphones** if you want to use a hardware mic.
2. Click **Record 5 sec**, speak and select **Listen**. The sample stays in memory and plays locally.
3. If the sample sounds right, click **Approve for session**, then **OK**. Press **Speak** separately to talk.

Opening Voice Safety mutes the mic. Changing inputs or losing the capture stream locks it again. The viewer never switches to the system mic automatically. Use **Mute & lock** to revoke approval.

Nearby voice retries stalled connections automatically. **Reconnect nearby** lets you retry muted without teleporting.

> **Using a voice changer?** The local test plays audio before WebRTC processing. It cannot confirm what others hear or detect an effect being bypassed on the same device. Retest after changing your routing or effects.

Mac voice uses native WebRTC. Vivox-only regions are unsupported. [Voice setup and troubleshooting](doc/macos-voice.md)

### Discord Rich Presence

Sharing is **off by default for each avatar**. With Discord desktop running, sign in to Second Life and open **Preferences → Discord**. Preview the activity card, choose **Private**, **Balanced** or **Social**, and click **OK** to apply.

Choose whether to share activity, elapsed time, display name, username, region, parcel, coordinates or a **Visit Location** link. Location details are withheld during teleports. **Hide restricted locations** also checks parcel and region access rules. Keep all location options off to keep your destination private. [Discord privacy guide](doc/macos-discord.md)

### Mesh imports and stability

- The [Second Life GLB rotation fix](https://github.com/secondlife/viewer/pull/6627) preserves local axes on newly imported GLB meshes. Existing uploads are unchanged.
- Voice indicators and group notifications now check that their controls are still valid before updating them. This addresses two recurring crashes during background updates.

## Building and credits

The [Mac build and testing guide](doc/macos-arm64.md) covers compiling from source, checking the app bundle and packaging a DMG.

Black Dragon is based on the [Second Life viewer](https://github.com/secondlife/viewer). See [NiranV’s Black Dragon blog](https://niranv-sl.blogspot.de/), the [original repository](https://github.com/NiranV/Black-Dragon-Viewer), the [license](LICENSE) and the [Second Life open source portal](https://wiki.secondlife.com/wiki/Open_Source_Portal).

[Official Second Life downloads](https://secondlife.com/downloads) · [Alternate viewers](https://wiki.secondlife.com/wiki/Linden_Lab_Official:Alternate_Viewers) · [Viewer licensing](https://wiki.secondlife.com/wiki/Linden_Lab_Official:Second_Life_Viewer_Licensing_Program)

[dmg]: https://github.com/azupuff/Black-Dragon-Viewer/releases/download/macos-v5.6.4-preview.5/Black-Dragon-5.6.4-macOS-arm64-5.dmg
[preview]: https://github.com/azupuff/Black-Dragon-Viewer/releases/tag/macos-v5.6.4-preview.5
[checksum]: https://github.com/azupuff/Black-Dragon-Viewer/releases/download/macos-v5.6.4-preview.5/Black-Dragon-5.6.4-macOS-arm64-5.dmg.sha256
[releases]: https://github.com/azupuff/Black-Dragon-Viewer/releases
