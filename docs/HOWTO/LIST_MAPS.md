# What the map dialog lists: `-listMaps`

`-listMaps` prints the maps the Skirmish map dialog shows, tab by tab, and the maps it found but left out, with the
reason. It opens no window, plays no sound and exits at once. It is safe while the game runs: it is a second
instance, it reads the folders and writes nothing into them (no `MapCache.ini`).

```
END.exe -listMaps                                  # Windows, the player's own folders
END.exe -listMaps -userDataDir D:\some\UserData    # another user data folder
GeneralsXZH.app/Contents/MacOS/run.sh -listMaps    # macOS
END -listMaps                                      # Linux
```

From PowerShell, wait for it and keep its output: `Start-Process END.exe -ArgumentList '-listMaps' -Wait
-RedirectStandardOutput maps.txt`.

## Output

Lines on stdout, each starting with `LIST_MAPS `:

```
LIST_MAPS user_data_dir='C:\Users\me\Documents\Command and Conquer Generals Zero Hour Data\' source=...
LIST_MAPS user_maps_dir='...\Maps' exists=yes map_cache_ini_exists=yes
LIST_MAPS game_maps_dir='Maps' (the game's archives and folder)
LIST_MAPS tab=END maps=1 rejected=0
LIST_MAPS map tab=END players=4 name='Straight to Hormuz (4)' file='maps\straight to hormuz\straight to hormuz.endmap'
LIST_MAPS tab=Official maps=41 rejected=2
...
LIST_MAPS tab=Unofficial maps=1 rejected=1
LIST_MAPS map tab=Unofficial players=6 name='Bay of Pigs (6)' file='c:\...\maps\bay of pigs\bay of pigs.endmap'
LIST_MAPS rejected tab=Unofficial file='...\maps\old\hormuz.endmap' reason='not in a folder of its own name: ...'
LIST_MAPS ok END=1 Official=41 Unofficial=1 rejected=3 lists_ms=420
```

- `source` says where the user data folder came from: `GENERALSX_USER_DATA_DIR` or `-userDataDir` (a launcher
  script or a map link), else the platform's default (Windows: Documents, also a OneDrive one; macOS:
  `~/Library/Application Support/GeneralsX/GeneralsZH`; Linux: the XDG data folder). A map is listed only if it is in
  this folder's `Maps`.
- Each tab lists what the dialog lists, in its order: start position count, then name; Unofficial has the solo maps
  first. Paths are in lower case, as the game keeps them.
- Reasons a map is left out: not in a folder of its own name (`Maps\<name>\<name>.endmap`), not a map the game can
  read, no name, a name another map of the same tab has (one of them shows), no start positions or too many.

## How it works

The dialog and `-listMaps` use the same code: `MapCache` reads the folders, `MapCatalog`
(`Core/GameEngine/Include/GameClient/MapCatalog.h`) builds each tab's list and its rejections, and the dialog fills
its list box from that list. `-listMaps` starts only what reading the maps needs (`GameEngine::initForMapLists`): the
file systems with the game's archives and mods (the official and END maps and their `MapCache.ini` are inside them),
the name keys (the map reader's waypoints) and the game's strings (the official maps' names).

No tab lists the END Editor's Play test copy (`<user data>/Maps/__EditorTest/__EditorTest.endmap`): it holds the
edited map under that map's own name, so it would show as a second copy of it under Unofficial Maps. `-listMaps`
prints it as a rejection, "the END Editor's Play test copy, not one of the maps".

CI: `scripts/qa/maps/check_list_maps.py <game> <map.endmap>` puts a map, a misplaced copy, a broken file and an
editor test copy into a throwaway user folder and checks the output (Woodpecker, macOS, Linux and Windows).

## The search by identity: `-listMapsIdentitySearch`

`-listMapsIdentitySearch` is `-listMaps` and then the replay list's search of a map by its identity (a replay whose
map is not found by its name: `MapCache::findMapByIdentity`) for an identity no map has, twice, each after an update
of the map cache, as each opening of the replay list does:

```
LIST_MAPS identity_search pass=1 computed=155 stored=0 found=no ms=700
LIST_MAPS identity_search pass=2 computed=0 stored=0 found=no ms=33
```

`computed`: the END identities read, converted and digested; `stored`: the ones taken from
`<cache>/endmap/identities.txt`, kept between runs by the same build (`-listMaps` writes nothing, that file
included). The second search computes none while no map file changed; computing them all at each opening was 2.3 s
on the Mac (card 1195). `check_list_maps.py` runs it and checks that.
