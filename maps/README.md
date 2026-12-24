# World maps

The world streams 32-metre cells around the player. The Mumbai extract takes priority inside its bounds. Outside it, the phase files define districts and the engine supplies a repeating procedural background.

## Mumbai

`osm/mumbai_worli/source.osm` contains a filtered OpenStreetMap way and node extract for longitude 72.805–72.833 and latitude 19.018–19.048. `city.features` is the runtime database derived from it. The origin is longitude 72.81670754, latitude 19.02427436. The positive X axis points east and positive Z points south.

The extract contains 1,804 building footprints, 1,971 road segments, 338 bridge segments and 34 park features. Buildings and parks use oriented bounding boxes. Roads and bridges use short segments. Coastline cells use the nearest coastline direction, so water boundaries are approximate. This is a limited extract of Mumbai and does not contain interiors or surveyed elevations.

Run `python tools/import_osm.py` to rebuild the runtime database from the checked-in source. `--clean-from path/to/export.osm` first replaces the source with a filtered extract. Run `python tools/check_city.py` to validate the result.

Map data © OpenStreetMap contributors. The source and derived feature database are available under the [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). See [OpenStreetMap copyright](https://www.openstreetmap.org/copyright).

## Phases

`phases/index.txt` lists the phases in load order. Phases 1–3 provide the original small district layout, which is superseded where the Mumbai extract overlaps it. Phases 4–8 extend east of the extract with desert, forest, cyber city, village and a base. Use the pause menu to travel to these regions.

`DESI_MAP 1` uses a `cells` block with one row per Z coordinate. `DESI_MAP 2` uses `fill SYMBOL` and optional `patch x z width height SYMBOL` entries. Patch coordinates are local to the phase. Origins and sizes are measured in cells. Overlapping phases and out-of-range patches are rejected.

| Symbol | District |
| --- | --- |
| C | Commercial |
| R | Residential |
| I | Industrial |
| P | Park |
| W | River |
| D | Desert |
| F | Forest |
| N | Cyber city |
| V | Village |
| B | Base |

The base is an unarmed environment with barracks and uniformed staff. Region geometry is currently stylized and repeats within each phase.
