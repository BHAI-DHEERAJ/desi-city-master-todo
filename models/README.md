# Model library

`imported/` contains licensed source models and their runtime OBJ/MTL conversions. Each folder includes `source.json` with the creator, source URL, license and checksum. The source GLB or ZIP is retained for editing and excluded from the APK. See [asset credits](../ASSET_LICENSES.md).

`crowd/` contains 24 CC0 human source GLBs and compact near and far DNC1 meshes with color and normal maps. See [NPCs and traffic](../docs/NPC_TRAFFIC.md) for conversion and runtime details.

The imported characters use joint groups for a simple procedural walk cycle. The renderer uses the model materials and, where needed, converted PPM color textures. The BMW source is reduced with `tools/import_bmw.py`. Other GLB models can be converted with `tools/import_glb.py --extract` and `tools/convert_model_textures.ps1`.

`buildings/`, `environment/` and `props/` contain editable project OBJ/MTL geometry. The houses, trees and dunes are stylized prototypes. Additional hand-authored character and vehicle studies are retained in `characters/` and `vehicles/`.

`include/desi/model_catalog.hpp` registers runtime meshes. Run `python tools/check_assets.py` after editing an OBJ or MTL. The validator does not generate geometry.
