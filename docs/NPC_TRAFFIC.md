# NPCs and traffic

## Current content

The crowd uses 24 distinct textured human meshes downloaded from Mint's CC0 library. They include civilian clothing, business clothing, a construction worker and a police officer. Each civilian has five possible clothing palettes, giving 116 selectable appearances including the officer. The meshes are static source models. The game adds procedural walking, running and idle motion using blended limb weights.

The renderer uses a near mesh and a reduced distant mesh for each character. Color and normal maps are included. The clothing palette mask preserves most skin tones, though some garments can retain their original colors. The sample roster is selected deterministically by location.

Mumbai traffic follows 109 paths derived from the OSM road extract. Eight vehicle bodies and nine paint choices give 72 body and paint combinations. Some traffic vehicles are marked as police cars. These combinations share meshes. The BMW remains the player's starter vehicle.

Walking officers patrol near roads. Speeding near an officer can incur a citation and a 50-credit fine. Citations and credits persist in the local save. Patrols and traffic are lightweight simulations with limited paths. Vehicles use rounded turnarounds at route ends and do not obey signals or route through intersections yet. Moving motorcycles include a seated rider.

## Controls

Tap RUN to toggle sprinting. Sprinting while moving uses stamina. Tap JUMP to jump while on foot. Stamina regenerates when resting or walking. TALK appears near a pedestrian and displays a short role-based line. The pause menu still provides region travel.

## Assets and conversion

Each folder in `models/crowd/` contains the original GLB, source metadata, near and far DNC1 meshes, and color and normal PPMs. The original GLBs and metadata stay in the repository and are excluded from the APK. The source models are published by Mint under CC0 1.0. Their source pages and hashes are recorded in `source.json`.

The offline converter `tools/import_crowd.py` requires Python and Pillow. It preserves the source geometry, creates blended limb weights and reduces the far mesh. Install Pillow in a local Python environment and run the converter when changing sources. Runtime code has no Pillow dependency.

Run `python tools/check_crowd.py`, `python tools/check_assets.py` and `python tools/check_city.py` to validate the checked-in assets. The native tests also read every packed crowd mesh and exercise traffic and player movement.

The traffic generator `tools/import_traffic.py` reads the checked-in OSM extract. Map data © OpenStreetMap contributors, available under the [ODbL](https://www.openstreetmap.org/copyright).
