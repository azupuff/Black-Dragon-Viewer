"""Check a local Black Dragon bundle before launching it."""
import plistlib
import subprocess
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

app = Path(sys.argv[1]).resolve() / "Contents"
source = Path(__file__).resolve().parents[1] / "indra" / "newview"
resources = app / "Resources"
plugin = resources / "SLPlugin.app" / "Contents"


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def executable(contents):
    info = plistlib.loads((contents / "Info.plist").read_bytes())
    return contents / "MacOS" / info["CFBundleExecutable"]


for binary in [
    executable(app), executable(plugin),
    *[app / "Frameworks" / f"lib{name}.dylib" for name in ("llwebrtc", "openal", "alut", "ndofdev", "SDL3")],
    plugin / "Frameworks" / "media_plugin_cef.dylib",
    plugin / "Frameworks" / "media_plugin_libvlc.dylib",
    plugin / "Frameworks" / "Chromium Embedded Framework.framework" / "Chromium Embedded Framework",
]:
    subprocess.run(["lipo", "-verify_arch", "arm64", str(binary)], check=True)

for pattern in [
    "app_settings/camera/*.xml", "app_settings/settings_blackdragon.xml",
    "skins/default/xui/en/floater_snapshot.xml", "skins/default/xui/en/floater_big_preview.xml",
    "skins/default/xui/en/floater_poser*.xml", "skins/default/xui/en/floater_camera*.xml",
    "app_settings/shaders/class1/deferred/SMAAResolve*.glsl",
    "app_settings/shaders/class*/deferred/volumetricLightF.glsl",
    "app_settings/settings_per_account.xml", "skins/default/xui/en/floater_preferences.xml",
    "skins/default/xui/en/panel_preferences_discord.xml", "skins/default/textures/icons/bd_presence.png",
    "app_settings/gamecontrollerdb.txt", "skins/default/xui/en/panel_preferences_game_control.xml",
    "app_settings/settings.xml", "skins/default/xui/en/panel_preferences_voice_safety.xml",
    "fonts/SecondLife-game-control.ttf", "featuretable_mac.txt", "blackdragon.icns",
]:
    files = list(source.glob(pattern))
    require(files, f"No source files for {pattern}")
    for original in files:
        copy = resources / original.relative_to(source)
        require(copy.read_bytes() == original.read_bytes(), f"Outdated resource {copy}")

# LLTabContainer resizes the action panel after its children have been laid out.
# Missing top anchors leave the movement controls behind the mapping tables.
controls = ET.parse(resources / "skins/default/xui/en/panel_preferences_game_control.xml")
actions = controls.find(".//panel[@name='tab_action_mappings']")
require(actions is not None, "Missing Action Mappings tab")
for name in ("walk_at", "run_at", "walk_label", "run_label", "turn_label", "stick_feedback"):
    widget = actions.find(f"./*[@name='{name}']")
    require(widget is not None and "top" in widget.get("follows", "").split("|"),
            f"Game Controls requires a top-anchored {name}")

links = subprocess.check_output(["otool", "-L", str(executable(app))], text=True)
require("@rpath/libSDL3.dylib" in links, "Viewer must load its packaged SDL3 library")
symbols = subprocess.check_output(["nm", "-gU", str(app / "Frameworks/libllwebrtc.dylib")], text=True)
require("_bdWebRTCFrame" in symbols, "Missing Mac voice bridge")
require(plistlib.loads((app / "Info.plist").read_bytes()).get("NSMicrophoneUsageDescription"),
        "Microphone permission description missing")
print("Verified arm64 viewer, media, photography, Discord, Game Controls and Voice Safety resources.")
