# Discord Rich Presence in Mac Preview 2

Open Discord desktop, sign in to Second Life and choose **Preferences → Discord**. Sharing starts off for each avatar. Preview your choices before enabling **Share this avatar’s activity with Discord desktop**. Click **OK** to apply, or **Cancel** to discard the draft. The preview shows what the viewer would send. Discord controls the final layout and audience.

| Preset | Information shared when enabled |
| --- | --- |
| Private | Black Dragon and Second Life |
| Balanced | Also shows activity and elapsed session time |
| Social | Adds a link to the fork's releases to Balanced |

Every preset resets personal and location permissions. Choose each extra field yourself. The display name option omits default names that would reveal your username. A custom name or parcel name may still identify you. Session duration counts from entering the world, including time before you enabled sharing.

Activity follows Away status, Snapshot, Poser, build mode, Appearance, flying and exploring, in that order. Ratings, chat, photos, UUIDs and nearby avatars are excluded. Changes during movement can take about 15 seconds to appear. Discord may cache an earlier status. Turning sharing off and clicking **OK** requests a clear, as does logging out.

## Location privacy

* Region and parcel names are separate choices. Coordinates require region sharing. The Visit Location button requires both region and coordinates and links to Second Life Maps. Anyone seeing it can copy the destination.
* Leave **Hide restricted locations** on to suppress all location details when the region lacks external visibility, parcel avatar visibility is off, or group, list or pass access restrictions are present. These checks cannot identify every private home or event.
* During teleport or while parcel information is unavailable or mismatched, the viewer withholds location even with protection off. For maximum privacy keep all location options off.

## Setup and troubleshooting

The Mac build uses Discord application ID `1583217794332369007`. Only the application owner needs the [Developer Portal](https://discord.com/developers/applications). Upload the viewer icon under **Rich Presence → Art Assets** as `black_dragon`. The application name comes from Discord. To export the icon from the checkout run

```sh
sips -s format png -z 1024 1024 indra/newview/blackdragon.icns --out black_dragon.png
```

The viewer uses Discord's local desktop socket. No bot, token, client secret or OAuth redirect is required. If disconnected, check that Discord desktop is running as the same Mac user. The viewer retries every 15 seconds. “Discord acknowledged” means the client accepted the update. Discord's own activity privacy controls still determine who can see it. Discord may also detect running games independently.

After building, run `./scripts/test-macos-discord.sh` to test card filtering and a temporary local socket. No activity is posted by the tests.
