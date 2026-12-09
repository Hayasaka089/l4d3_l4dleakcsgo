# LightmappedGeneric surface controls

## Integration

The registered shader remains LightmappedGeneric. No VTF was modified, no new sampler or static combo was added. Existing detail blend modes, baked directional lightmaps, SSBump, Phong and mask ownership are retained. New material parameters and helper fields are TERROR-only; the shared helper uploads identity constants for other callers. HLSL additions use SM3 only; SM2/SM2b retain their previous algorithms.

Files: materialsystem/stdshaders/lightmappedgeneric_dx9.cpp (parameters and mapping), lightmappedgeneric_dx9_helper.h/.cpp (defaults and both draw paths), lightmappedgeneric_ps2_3_x.h (surface calculations). Directory.Build.targets copies the changed HLSL header into both deployed shader-source trees after the stdshader target is built. The engine already supports dynamic native shader compilation and source-keyed caching. The verification below did not link or deploy a DLL.

## Parameters

| Parameter | Default | Meaning |
|---|---:|---|
| $normalstrength | 1 | XY normal strength, clamped 0..4, followed by normalization. Applies only to ordinary normals, never SSBump. |
| $normalblendrnm | 0 | Reoriented normal mapping for existing $bumpmap + $bumpmap2 + $addbumpmaps 1. Existing bump transforms/scales remain available. No effect on layer interpolation or SSBump. |
| $detailcontrast | 1 | Contrast around neutral 0.5 for detail mode 0; does not touch alpha. |
| $detailfadestart / $detailfadeend | 0 / 0 | Smooth distance fade in world units, for decorative modes 0 and 7 only. Disabled unless end > start. Does not fade encoded masks or SSBump weights. |
| $envmaproughness | -1 | Optional cubemap mip bias, 0..1. No roughness is inferred from color or masks. $noenvmapmip takes precedence. |
| $envmapf0 | -1 | Optional Schlick reflectance, 0..1. Legacy Fresnel retained when negative. Envmap tint and masks are still respected. 0.04 is a useful dielectric starting point, not a material classifier. |
| $bumpalphaheight | 0 | Explicit declaration that existing bump alpha contains authored height. Never set this merely because a normal map has alpha. |
| $parallaxscale | 0 | Height amplitude in bump UV units, clamped 0..0.1. Zero disables all height fetches. |
| $parallaxsteps | 0 | 0 selects single-fetch offset mapping. Positive values clamp to 8..24 POM steps with early exit and intersection interpolation. |

Parallax requires all of: SM3, ordinary bump map, explicitly declared height, nonzero scale, one base layer, one normal map, no seamless mapping, no bump/envmap/normal-alpha mask and no anisotropy. It adjusts base, bump and detail UVs together using their screen derivatives, respecting their different transforms. Degenerate UV gradients and extreme grazing angles are guarded. It does not displace geometry, alter silhouettes, depth buffers or shadows. The existing separate additive flashlight shader retains its legacy sampling/normal/detail path; these new surface controls are implemented in the lightmapped pass, not yet in that shared flashlight pass. Do not regard this as complete parallax illumination under flashlights.

## Examples

porting/examples/lightmappedgeneric/brick_detail.vmt and wet_roof.vmt use paths found in the existing loose Valve-compatible materials. They are opt-in examples, not replacements installed over maps. In a normal-mapped material, add $normalstrength 1.1 to adjust its existing normal. For RNM add $normalblendrnm 1 to an existing $addbumpmaps 1 material and retain both normal textures/transforms.

Only if a normal map is known to contain a height channel, the following properties enable POM:

```vmt
"$bumpalphaheight" "1"
"$parallaxscale" "0.02"
"$parallaxsteps" "16"
```

No supplied vanilla material was assumed to contain such height data. The wet-roof normal alpha is already used as a reflection mask, so height is deliberately not enabled there.

## Scope and limits

Cubemap mips provide an inexpensive rough-reflection approximation, not GGX-prefiltered specular IBL. Fresnel-Schlick is optional and does not replace baked diffuse lighting. No GGX BRDF, procedural geometry relief or micro-occlusion has been added. A color texture does not provide trustworthy height/roughness. Procedural noise could provide synthetic grain but is not recovered geometry; this implementation instead reuses existing detail textures and normals. Materials lacking the required textures keep their legacy appearance.

Uniform branches avoid extra height/cubemap texture fetches when disabled, but add SM3 instructions and constant uploads. Actual GPU cost, all-permutation compilation, visual quality and screenshot comparisons remain unmeasured. POM should be reserved for selected surfaces, not applied globally to large maps.

## Verification (2026-11-18)

- Production HLSL compiled through D3DCompiler_47 for 49 representative permutations across ps_3_0, ps_2_b and ps_2_0. Includes base, normals, SSBump, seamless, detail modes 0/7/10/11, dual normals, layered surfaces, reflection masks, anisotropy, CSM/Phong, preview, slowpath, encoded detail and complex CSM/layer/detail2. See porting/tests/compile_lightmapped_surface_hlsl.py and porting/logs/lightmapped_surface_hlsl.json.
- The two changed C++ translation units compiled in Release x64 through the real stdshader_dx9_terror project. See porting/logs/lightmappedgeneric_dx9.cpp.log and lightmappedgeneric_dx9_helper.cpp.log. Existing warnings in shared headers/build paths remain.
- Not a full engine build, not a link/deploy, not an in-game render/performance test. No claim of visually verified improvement or exhaustive compatibility.

## References

- RNM: https://blog.selfshadow.com/publications/blending-in-detail/
- DX9 derivatives: https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-ddx
