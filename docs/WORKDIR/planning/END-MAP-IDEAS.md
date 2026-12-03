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

Built for the second playtest (03/12/2026, END-TRIGGERS-DESIGN.md 13.2): the areas, the radar event
(`radar.create_event`) and the flashing income line, on the map "Hormuz Playtest 2".
- Owner, after playtest 2: AI replays only show the mechanic runs; people will play differently.
  And any players may simply destroy the derricks, and then the mechanic degenerates into the
  usual game. To keep in mind in the next playtests.

Fixed after the second playtest (03/12/2026, END-TRIGGERS-DESIGN.md 13.3), on "Hormuz Playtest 3": the level no
longer flickers at the cap (it falls only a whole level below its threshold), a ping only when the level really
rises, a smaller Center clear of the bases (1175..2325), no points for GLA holes, the bodies of poisoned or burnt
soldiers and civilian buildings, the uncaptured derricks pay nobody (the neutral player), $100 from the start.
