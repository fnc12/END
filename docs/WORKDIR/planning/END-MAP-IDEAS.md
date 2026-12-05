# END map ideas (owner)

Ideas the owner wrote down for later. Not planned yet; nothing here is a decision about numbers.

## Crawling infantry (owner, 03/12/2026)

A skirmish map, the same as the stock game in everything else, where the two basic barracks
infantry of every side (the rifleman and the rocket soldier: 6 units) get a new ability: **crawl**.

- Like the Alliance footmen's Defend in Warcraft III: a hotkey (for example C) toggles it.
- While crawling the unit plays its own crawl animation, moves 2 times slower and takes 2 times less
  damage, as if it crawls dodging the bullets.
- Only on this one map, not for the whole mod.
- Needs: a crawl animation for each of the 6 units, so an animation editor in the END Editor; the
  ability itself (a toggle like the engine's existing toggles; mirror the engine's terms).
- Open, for the owner: free from the start, or an upgrade. If an upgrade: in the Palace, the
  Strategy Center and the Propaganda Center, or in the Barracks.

## The oil mechanic must show itself (owner, 03/12/2026)

From the first Hormuz playtest on Tournament B (the price never moved: nobody fought in the
"Strait" area):
- Playtest areas: a square in the middle of the map, half the map's width (a quarter of its area),
  where every attack passes; separate areas around the oil derricks; the bottom-left and top-right
  corners with the extra resources.
- When a fight pushes the price (the death that crosses a level), ping that spot on the map for
  everybody, like Warcraft III's Alt+click ping: not "danger", just "something is going on here".
- Make the oil price change noticeable (the income line changes; maybe animate it).
- A real Hormuz map can't be split by water between players: they could fight only by air, and a GLA
  player couldn't reach the enemy at all.
  The owner's answer (05/12/2026): a capturable tech shipyard that builds ships, `END-SHIPYARD-DESIGN.md`.

Built for the second playtest (03/12/2026, END-TRIGGERS-DESIGN.md 13.2): the areas, the radar event
(`radar.create_event`) and the flashing income line, on the map "Hormuz Playtest 2".

Fixed after the second playtest (03/12/2026, END-TRIGGERS-DESIGN.md 13.3), on "Hormuz Playtest 3": the level no
longer flickers at the cap (it falls only a whole level below its threshold), a ping only when the level really
rises, a smaller Center clear of the bases (1175..2325), no points for GLA holes, the bodies of poisoned or burnt
soldiers and civilian buildings, the uncaptured derricks pay nobody (the neutral player), $100 from the start.

## Custom campaigns (owner, 04/12/2026)

The editor needs custom campaigns, like the Heroes of Might and Magic III campaign editor
(`.endcampaign`, already approved as the extension).

**Campaign context carried between missions.** Like Heroes II: an optional extra quest done in one
mission pays off some missions later. Open, for the owner (any variant is fine, the logic must be
whole):
- Heroes III: campaign progress comes back only by loading a save; you can't start again from the
  middle.
- Warcraft III: you can start from any mission you reached; then the carried context is an
  "average" one (an optional item taken in mission 4, like an orb of fire, is in mission 5 only if
  you played mission 4; starting at 5 gives you only the ordinary things).

**A campaign about Colonel Burton (EA's character).** Working title along the lines of "Burton:
First Light" (a nod to the game about the young James Bond), about Burton before he was a
colonel; or simply separate Burton missions. Legal side: to be checked before anything is
published.
- Mission idea: Burton with a group of Rangers must get in somewhere. Rangers can't climb rocks.
  Burton climbs alone; his handler on the radio drops him an ability, a bottle of a stimulant (never
  name the real drug: it is banned from mention in some countries), and Burton treats the Rangers
  to it. They get the ability to climb rocks ("it gives them courage").

## A capturable superweapon: a lightning storm (owner, 04/12/2026)

A map element, outside the campaign. Generals has no weather superweapon (Red Alert 2's Allied
weather control device's lightning storm, about as strong as a nuke). A new tech building in the
middle of a 2-player (maybe 4) map: whoever captures it gets the storm, with a countdown like the
other superweapons.
- Owner's idea, not settled: the building can't be destroyed. When you "kill" it, it becomes yours,
  heals back about 30% and becomes invincible; its countdown pauses while it is invincible and it
  repairs. Once repaired it is vulnerable again: others can take it, you wait for the countdown.
- Needs beautiful effects: clouds, lightning, sounds.

## Rewinding time (owner, 04/12/2026)

Like Prince of Persia: The Sands of Time. Hold a key (R) and everything really rolls back, with a
grand effect; the screen rolls back too, nobody can give orders during it, and every player sees
the effect.
- A stock of rewind: for example up to 30 seconds; holding R for 5 seconds spends 5.
- Solo play first; in multiplayer it would be fun too, if wanted.
- The owner rejected the earlier idea of sending units into a past copy of the game (two parallel
  realities): too hard, and predicting the future from a changed past makes no sense.
- Technically the engine has to go backwards: today a replay only goes forward. The owner's sketch:
  keep the states from the start of the game, with a set of reverse changes for every state after
  the first.

**The same for playtests (the owner's main reason).** Pause, roll back a bit, ask the editor to
change something hot, continue, instead of replaying the whole game after every change.
- Hot changes that should be safe: models, sounds.
- Triggers: a running trigger finishes in its old version, then the old version is dropped and
  every new run uses the new one; a trigger with no new version runs this last time and never again.

## Production queue: stacks instead of 9 single units (owner, 05/12/2026; planned, not scheduled)

Today a factory's queue holds at most 9 entries (`ProductionUpdate` `MaxQueueEntries`, default 9,
`ProductionUpdate.cpp:108`, an INI field per factory), one unit per entry. Not changed by
TheSuperHackers or GeneralsX (checked in our history, 05/12/2026).

Owner's idea, like Cossacks:
- Keep 9 queue buttons, but identical units ordered one after another make one stack: one icon with
  a number (10, 20, 30 soldiers of one kind in one entry).
- Ordering 5 at once takes the money for 5 at once.
- Click: +1. Shift+click: +5. Right click: -1. Shift+right click: -5 (the same keys as the editor).
- A modifier+click makes the stack endless (keeps producing). Ctrl+click on a Mac is the system's
  right click, so the Mac needs another key (Cmd+click, or Cmd+Shift+click: open).
- **(owner, 05/12/2026)** Removing a whole stack: the endless key with the right button (Cmd+right
  click on a Mac, Ctrl+right click on Windows).
- **(owner, 05/12/2026)** An endless stack pays for each unit at the moment that unit is ordered;
  with no money it pauses, like Cossacks.
