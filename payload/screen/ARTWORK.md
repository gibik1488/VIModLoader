# Catalog images and text

The mod list, detail page and catalog share the same local images in the `covers` array of `page.html`. The identifiers below follow the order of the release table. The images belong to the original contributors. The interface displays their artwork at thumbnail resolution and does not request external images.

| ID | Mod | Source |
|---|---|---|
| 1 | Homestead | [README wordmark for dark backgrounds](https://git.gtahub.st/seven/homestead/src/commit/f956ff0a6d9e1e9427e434c4215daea17246cb4e/assets/homestead-dark.png) |
| 2 | Kerosene | [Transparent icon](https://github.com/ACDevkit/Kerosene/blob/dc655208859110f9fb9e67a0ddb5a1341a30803a/art/kerosene-icon-transparent-trimmed.png) |
| 3 | Fight Club VI | [Project icon](https://github.com/eyedeuh/Fight-Club-VI/blob/de8224a9b4a85540284a7bda5dcd4c8c753b3490/images/FightClub-icon.png) |
| 4 | SuperGTA | [v1.3.2 release](https://github.com/iDannyMZ/SuperGTA/releases/tag/v1.3.2), `packages/superman/plugins/scripts/superman_pose/menu_head.png` |
| 5 | VI Emotes | [v2.0.1 release](https://github.com/skicarver522/VI-Emotes/releases/tag/v2.0.1), in-game Breakdown icon at `scripts/vi_emotes/rdr/breakdown/icon.png` |
| 6 | GTAmari | [Author's beach screenshot from the README](https://github.com/StackOwOFlow/GTAmari/blob/6088e92449aa41988d31598fbb897a658837d3bc/docs/media/beach.webp) |
| 7 | VICEHUSTLING | [Project icon](https://github.com/Sylvester404/VICEHUSTLING/blob/c562c06e350b8e57487ffc8363b4a6dae9b579cb/icon-256.png) |
| 8 | Real Vehicles Pack | [Author's Huracán screenshot from the README](https://github.com/Politohh/gta6-real-vehicles-pack/blob/5e633666f41c14a0e35e13807a29acfec73d3a5a/screenshots/03-huracan-mountain.jpg) |

The README files are fetched at fixed revisions by `tools/catalog_deps.py`. Each file is verified against its SHA-256 digest and embedded for offline reading. The Changelog view displays the release author's text from the same API response as the version and date. Both views keep the source language. PC-specific instructions are part of the original project documentation.

The catalog checks published releases on first use and every 15 minutes while the web interface is active. The download and extraction rules are maintained separately from the documentation. Updates use the enabled or disabled location of the previous installation.
