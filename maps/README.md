# World maps

The world is divided into 32-metre cells. Files in `phases/` describe
contiguous sectors of the city. The index lists the sectors to load.
Geometry is generated only for cells near the player.

The first three sectors cover 12 × 8 cells, or 384 × 256 metres. Their
origins are expressed in cell coordinates. Rows run in increasing Z and
columns in increasing X. Cells outside these sectors use the procedural
district layout.

The format begins with `DESI_MAP 1`, followed by a phase number, origin,
size and a `cells` block. District symbols are listed below.

| Symbol | District |
| --- | --- |
| C | Commercial |
| R | Residential |
| I | Industrial |
| P | Park |
| W | River |

Add new non-overlapping sectors to `phases/index.txt`. The loader rejects
invalid symbols, dimensions and overlapping cells.
