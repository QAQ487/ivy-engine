# Sakura showcase assets

## Cherry trees

Mantissa Cherry Tree pack by Midge Sinnaeve (mantissa.xyz), licence CC0 1.0, linked from
[3DArt](https://www.3dart.it/en/download-free-tree-models-in-fbx-format/). Tree 001 is used.
The author asks to be named.

`tools/convert_sakura_tree.py` only simplifies the geometry (10 million triangles down to
`sakura_a.fbx` and `sakura_far.fbx`): each petal is a slightly enlarged quad through four of
its own vertices. The petal, bud and anther textures are the pack's own files, unchanged;
the bark texture is the pack's, resized to 1024.

## Ground and grass

- Textures from [Poly Haven](https://polyhaven.com), CC0: asphalt_02, leafy_grass, recoloured
  by `tools/gen_sakura_textures.py`, which also paints the petals on them and the falling
  petal sprite `petal.png` (original artwork).
- The grass tufts are the komorebi scene's grass_medium_01 meshes (see
  ../komorebi/CREDITS.md) with a spring-green texture (`grass_a/b.fbx`, `grass_spring.png`).
