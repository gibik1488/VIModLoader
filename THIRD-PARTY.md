# Third-party material

VIModLoader's own code is under the GPL-3.0 ([LICENSE](LICENSE)). It is built with, or contains, the material below, each under its own licence. If you share the `.elf`, share this file and `LICENSE` with it.

**No game files are included.** This fork embeds runtime dependencies, catalog artwork and documentation. Individual gameplay mods are downloaded separately. See [catalog credits](payload/screen/ARTWORK.md). The game directory contains version-specific addresses, identifiers and byte patterns.

| What | Where | Licence |
|---|---|---|
| [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk), John Törnblom | linked into the `.elf` | GPL-3.0-or-later |
| [ViceHook](https://github.com/0x000NULL/vicehook), Ethan Aldrich: its interface and paint table | downloaded by `dependencies.sh`, compiled in | MIT, below |
| [VISE](https://github.com/letilav0/vise), letilav0: its public plugin headers | downloaded by `dependencies.sh`, compiled in | MIT, below |
| [VISE](https://github.com/letilav0/vise) 1.2.2: the shape of its game UI table and what each function answers (adapted) | `port/pe/vise_gameui.h`, `vise_notice.cpp`, `vise_pictures.cpp` | MIT, below |
| [GTAmari](https://github.com/StackOwOFlow/gtamari), StackOwOFlow, and [its PS5 version](https://github.com/rigid94/gtamari), rigid94: how the game keeps its map | `port/pe/pc_map.cpp` (written anew from what they found) | MIT, below |
| GTA VI NativeDB, from ScriptHook VI: names and ids of the natives (adapted: turned into tables with the PS5 addresses) | `game/*/host_all_natives.h`, `host_pc_natives.h`, `vise_natives.h`, `natives_gen.h` | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| [stb_image, stb_truetype](https://github.com/nothings/stb), Sean Barrett | downloaded by `dependencies.sh`, compiled in | MIT or public domain |
| [minimp3](https://github.com/lieff/minimp3), lieff | `host/core/minimp3` | CC0 1.0 |
| [Selawik](https://github.com/microsoft/Selawik), Microsoft | `game/common/host_font.h` (drawn from it) and downloaded by `dependencies.sh` | SIL OFL 1.1 |
| [Anton](https://github.com/googlefonts/AntonFont), The Anton Project Authors | downloaded by `dependencies.sh`, built into the loader | SIL OFL 1.1 |
| [Barlow](https://github.com/jpt/barlow), The Barlow Project Authors | downloaded by `dependencies.sh`, built into the loader | SIL OFL 1.1 |
| [Gajraj One](https://github.com/googlefonts/gajrajone), The Gajrajone Project Authors | `payload/screen/fonts` | SIL OFL 1.1, [OFL.txt](payload/screen/fonts/OFL.txt) |

Learned from, no code copied: [OpenLeonidaMenu](https://github.com/jamesst20/OpenLeonidaMenu) (entering through data on firmware 14.42) and psstats (how a home-screen tile is registered), both MIT.

GTA VI and its marks belong to Rockstar Games / Take-Two Interactive. PlayStation and PS5 belong to Sony Interactive Entertainment. This project is not affiliated with any of them.

## ViceHook

```
MIT License

Copyright (c) 2026 Ethan Aldrich

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## VISE

```
MIT License

Copyright (c) 2026 letilav0

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## GTAmari

```
MIT License

Copyright (c) 2026 Ethan Aldrich
Copyright (c) 2026 StackOwOFlow

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Fork dependencies

The build downloads the [VISE Runner 1.2.5](https://github.com/letilav0/VISE/releases/tag/v1.2.5) runtime and library, and [ViceLua from ViceHook 0.38.1](https://github.com/0x000NULL/vicehook/releases/tag/v0.38.1). See the VISE and ViceHook notices above. Pinned versions and hashes are in [catalog_deps.py](tools/catalog_deps.py). The original text and artwork of each catalog entry are credited in [ARTWORK.md](payload/screen/ARTWORK.md).

### yyjson 0.12.0

Copyright (c) 2020 YaoYuan <ibireme@gmail.com>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

### PicoSHA2 1.0.1

The MIT License (MIT)

Copyright (C) 2017 okdshin

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
