# Reviewed HUD runtime art

<a id="presentation-20261226"></a>
**26 December 2026.** The runtime HUD is supplied as [GPoliceHUD.bin.gz](GPoliceHUD.bin.gz). [Build and verify](../../BUILDING.md#menu-artwork-and-crt) before launching. The earlier reconstruction notes describe how the artwork was made.

`GPoliceHUD.bin` contains the 49 approved phosphor HUD textures, including the smoothed aradar02. `GPoliceHUD.json` records source/review hashes, owner handles and output dimensions. These are derived runtime files; editable masters remain under [the review package (text)](../../docs/design-reviews/hud-phosphor-review-v1/Browse.txt).

The cockpit and four target symbols are excluded. Original game archives are unchanged. See [installation, ownership, validation and recovery](../../docs/HUD-PHOSPHOR.md).

The current GPHUD004 pack stores clean/phosphor planes and isolates 60 glyphs in each font atlas and records core-ink bounds for health centring. It requires the matching updated native executable. Authored gauge artwork and review masters are unchanged; restore the executable and pack together when rolling back to older formats. PhosphorIntensity controls startup blending independently of the Remastered switch. Segmented digits receive the documented heavier stroke recipe.
