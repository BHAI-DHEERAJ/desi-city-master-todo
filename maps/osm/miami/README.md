# Miami streamed world

The Miami region covers a 9.216 × 9.216 km rectangle, including mainland, waterfront, islands and water. It consists of 324 tiles, each 512 × 512 m. The engine loads tiles around the player and evicts them as the player travels. The pause menu provides a Miami spawn.

The source is a filtered extract from [BBBike’s Miami OpenStreetMap download](https://download.bbbike.org/osm/bbbike/Miami/). Map data is © OpenStreetMap contributors and available under the [Open Database License](https://opendatacommons.org/licenses/odbl/1-0/). Source hashes and filtering notes are in `source.json`.

Rebuild the tiles from the checked-in `source.osm.gz` using `python tools/import_miami.py` from the repository root. To refresh the filtered source, download the BBBike XML archive and run `python tools/import_miami.py --extract path/to/Miami.osm.gz`. Run `python tools/check_miami.py` to validate the tiles.

Buildings use oriented bounding boxes with estimated heights. Water is classified on 32 m cells using coastlines and mapped water polygons. Roads and bridges are simplified into segments. The source contains geographic data, with approximated game geometry and shared interiors.
