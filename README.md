# AxolotlBucketIcons

A client-side [LeviLamina](https://github.com/LiteLDev/LeviLamina) mod for Minecraft Bedrock that makes axolotl buckets show which axolotl is inside. Every colour gets its own icon, adult and baby, in the hotbar, the inventory and in your hand.

Java Edition players may know this from [Axolotl Bucket Fix](https://modrinth.com/mod/axolotl-bucket-fix). This mod uses its textures.

| | Lucy | Wild | Gold | Cyan | Blue |
|---|---|---|---|---|---|
| Adult | game icon | ✓ | ✓ | ✓ | ✓ |
| Baby | ✓ | ✓ | ✓ | ✓ | ✓ |

## Install

The mod has two parts: the mod itself, which picks the icon, and a texture pack, which holds the pictures.

1. **Mod.** With [lip](https://github.com/futrime/lip):

   ```
   lip install github.com/rossfork7-glitch/axolotl-bucket-icons-bedrock
   ```

   Or download `axolotl-bucket-icons-bedrock-client-windows-x64.zip` from the [latest release](https://github.com/rossfork7-glitch/axolotl-bucket-icons-bedrock/releases/latest) and copy the `AxolotlBucketIcons` folder into your `mods` folder.

2. **Texture pack.** Download `AxolotlBucketIcons.mcpack` from the same release and open it to import it. Then turn it on in **Settings > Global Resources**.

Without the texture pack the mod does nothing, and buckets keep their normal icon.

## Notes

- Client only. It works on any server or world, because nothing about the bucket changes, only how it's drawn on your screen.
- Adult lucy uses the game's own bucket icon, so a resource pack that changes `bucket_axolotl.png` still shows its picture there.
- Want your own art for one of the buckets? Put a resource pack above this one with a replacement for the matching file in `textures/items/axolotl_bucket_icons/`.
- Built for LeviLamina 26.60.13 (Minecraft 1.26.60.05).

## Building

```
xmake f -a x64 -m release -p windows --target_type=client -y
xmake -y
```

The texture pack source is in `pack/`. Zip its contents and rename the file to `.mcpack` to build it.

## Credits and licence

- Bucket textures are from [Axolotl Bucket Fix](https://modrinth.com/mod/axolotl-bucket-fix) by **coldlavalamp**, used under the LGPL-3.0.
- This project is licensed under the GNU Lesser General Public License v3.0. See `COPYING.LESSER` and `COPYING`.
