# Credits

## Community maps

Maps made by the community that ship with END in the END Maps tab (inside `EndMaps.big`), with their authors'
permission. Their files are in the repository as the authors shared them; the release saves them as END maps
(`scripts/release/build-end-maps.sh`).

### Pripyat V3 (1v1) - by belzebubukas

- Author: **belzebubukas** (Discord, The Command Center).
- Source: shared in The Command Center's #map-sharing on 15/12/2026:
  https://discord.com/channels/442392603338735619/728989644871434343/1582710143727173775
- Permission (16/12/2026), to add it to END's map list with his name and the link: "Go for it, gl with the mod".
  Derivatives of the map are allowed too: "Uhh if you wanna make a derivative of the map or something, go ahead. I'm
  not doin any work tho if that's what you're asking".
- Files: `scripts/qa/maps/pripyat/Pripyat V3/` (the author's `Pripyat V3.map`, `map.ini` and `Pripyat V3.tga`,
  unchanged). In the game's END map the credit is in its `readme.txt`, and the map got a name string so the list
  shows "Pripyat V3" (`scripts/qa/maps/pripyat/build_pripyat_map.py`).

## Sounds

Sounds that END maps carry in their files (the editor's `map.audio.add`).

### Teleport In Arrival - by Qvantor

- Author: **Qvantor** (freesound.org).
- Source: https://freesound.org/people/Qvantor/sounds/880773/
- License: CC0 (public domain dedication).
- Used as: Colonel Burton's respawn sound in the map Corridors (`CorridorsRespawn`), converted to a mono 16 bit WAV
  (`scripts/qa/maps/corridors/audio/CorridorsRespawn.wav`, `afconvert -f WAVE -d LEI16 -c 1`).
