# FNXF XIII-2
Static Recompilation of FINAL FANTASY XIII-2 for Nintendo Switch

No game files are in this repository.

If you want to contribute, you can send me `fnxf_xiii_2_variants.txt` and `fnxf_xiii_2_uam_paths.txt` from `fnxf_xiii-2/shaders` folder after playing some part of game, the best would be if you would send it after finishing whole game.

## Additions over the Xbox 360 release

A settings menu at the first start (smash A button after launching homebrew to show it again), with separate graphics settings for handheld and docked:

- Language: English, German, French, Spanish, Italian, and the language packs in `/switch/fnxf_xiii-2/lang` (below)
- Frame interval: 1 to 4 display refreshes a frame (2, the default, is 30 FPS; 1 is 60 FPS at 60 Hz)
- Resolution of the 3D scene: 1024x576, 1280x720 (the game's own, the default), 1600x900, 1920x1080
- Dynamic resolution (the default: down to 50% of the resolution)
- Anti-aliasing, one choice for both modes: off, MSAA 2x (the game's own, the default), MSAA 4x, MSAA 8x or FSR 3.1
- Upscaler, one choice for both modes: Lanczos (the default) or FSR 1
- The list of achievements

Additional improvements:
- A popup when an achievement is unlocked
- 1920x1080 output when docked on a 1080p TV
- The Switch's buttons in the game's interface
- Removed the popups about selecting user and mass storage device, removed mass storage device option from save menu
- Game detects properly Final Fantasy XIII saves from my FNXF XIII port for additional content unlocked
- Removed everything related to online functionalities from main menu and settings

## Performance
Game on Xbox 360 already had bad performance, this release doesn't magically make it better. 

- 1.0.2 release: All prologue cutscenes run at almost locked 30 FPS with stock handheld clocks at default settings, but prologue battles drop to around 20 FPS pretty often.
- 1.1.0 release: Prologue battles drop to around 27 FPS from time to time.

Game itself later drops FPS heavily (from which the heaviest on CPU is when we go outside first time with Serah, dropping to 10-20 FPS because all NPCs and monsters you see are not scripted, full AI and physics are used) so it's required to overclock CPU to as high as you can + RAM for extra FPS. With only CPU overclocked to 1963 MHz (so GPU stays at 460 MHz and RAM at 1331 MHz) you get 99% of game at 30 FPS.

## Required game files

The Xbox 360 release with Title ID `53510806` and Media ID `02E81F15`, and its Title Update 6 (so version is 0.0.6.11): the port is made for the updated game and does not work without it.

Its texts are in English, German, French, Spanish and Italian. More languages through language packs, more below.

Skip to "Game data" section if you downloaded NRO from Releases.

## Tools (Windows)
```
    winget install Kitware.CMake
    winget install Ninja-build.Ninja
    winget install Python.Python.3.14
    winget install LLVM.LLVM --version 20.1.0
    winget install Microsoft.VisualStudio.BuildTools --override "--passive --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
```

Git (`winget install Git.Git`) is needed only by `build_ppc_tests.bat`.

devkitPro is not in winget. Install it with its installer (https://github.com/devkitPro/installer/releases,
"Switch Development"), then in the devkitPro MSYS2 shell:

    pacman -S switch-dev switch-zlib switch-zstd

Set `DEVKITPRO` to devkitPro's folder in Windows `PATH` variables.

## Building

1. Put `default.xex`, `z0070.xex`, `z0130.xex`, `z0160.xex` and `z0161.xex` from the disc, and the title update's `default.xexp`, `z0070.xexp`, `z0130.xexp`, `z0160.xexp` and `z0161.xexp`, into `app/assets/`.
2. Run `build_switch_batched.bat`. The result is the folder `out/fnxf_xiii-2`.
3. Copy `fnxf_xiii-2` to the SD card's `/switch`.

## Game data

On the SD card, into `/switch/fnxf_xiii-2/assets`:

1. Copy the contents of the disc.
2. Copy the title update's files.

Full file tree expected:
```
switch
└── fnxf_xiii-2
    ├── assets
    │   ├── alba_data
    │   │   ├── img.key
    │   │   ├── movie
    │   │   │   └── moviee.x360.bin
    │   │   ├── sys
    │   │   │   ├── filelist_scre.x360.bin
    │   │   │   ├── fileliste.x360.bin
    │   │   │   ├── movieliste.x360.bin
    │   │   │   ├── white_imgdat_0.x360.bin
    │   │   │   ├── white_imgdat_1.x360.bin
    │   │   │   ├── white_imge.x360.bin
    │   │   │   └── white_scre.x360.bin
    │   │   └── zone
    │   │       ├── white_z0010e_img.x360.bin
    │   │       ├── white_z0010e_img2.x360.bin
    │   │       ├── white_z0020e_img.x360.bin
    │   │       ├── white_z0020e_img2.x360.bin
    │   │       ├── white_z0030e_img.x360.bin
    │   │       ├── white_z0030e_img2.x360.bin
    │   │       ├── white_z0043e_img.x360.bin
    │   │       ├── white_z0043e_img2.x360.bin
    │   │       ├── white_z0052e_img.x360.bin
    │   │       ├── white_z0052e_img2.x360.bin
    │   │       ├── white_z0060e_img.x360.bin
    │   │       ├── white_z0060e_img2.x360.bin
    │   │       ├── white_z0070e_img.x360.bin
    │   │       ├── white_z0070e_img2.x360.bin
    │   │       ├── white_z0080e_img.x360.bin
    │   │       ├── white_z0080e_img2.x360.bin
    │   │       ├── white_z0092e_img.x360.bin
    │   │       ├── white_z0092e_img2.x360.bin
    │   │       ├── white_z0114e_img.x360.bin
    │   │       ├── white_z0114e_img2.x360.bin
    │   │       ├── white_z0130e_img.x360.bin
    │   │       ├── white_z0130e_img2.x360.bin
    │   │       ├── white_z0157e_img.x360.bin
    │   │       ├── white_z0157e_img2.x360.bin
    │   │       ├── white_z0160e_img.x360.bin
    │   │       ├── white_z0160e_img2.x360.bin
    │   │       ├── white_z0191e_img.x360.bin
    │   │       ├── white_z0191e_img2.x360.bin
    │   │       ├── white_z0210e_img.x360.bin
    │   │       ├── white_z0210e_img2.x360.bin
    │   │       ├── white_z0220e_img.x360.bin
    │   │       ├── white_z0220e_img2.x360.bin
    │   │       ├── white_z0230e_img.x360.bin
    │   │       ├── white_z0230e_img2.x360.bin
    │   │       ├── white_z0240e_img.x360.bin
    │   │       └── white_z0240e_img2.x360.bin
    │   ├── default.xex
    │   ├── default.xexp
    │   ├── filelist_patch_e.x360.bin
    │   ├── filelist_patch_scr_e.x360.bin
    │   ├── nxeart
    │   ├── white_patch_e.x360.bin
    │   ├── white_patch_scr_e.x360.bin
    │   ├── z0070.xex
    │   ├── z0070.xexp
    │   ├── z0130.xex
    │   ├── z0130.xexp
    │   ├── z0160.xex
    │   ├── z0160.xexp
    │   ├── z0161.xex
    │   └── z0161.xexp
    ├── dlcs
    ├── fnxf_xiii-2_o3_lto.nro
    ├── fnxf_xiii-2_o3_lto.sym
    ├── lang
    │   └── pl.zip
    └── shaders
        ├── fnxf_xiii_2_uam_paths_release.txt
        └── fnxf_xiii_2_variants_release.txt
```

List of DLCs that gives you access to whole post release content, not obligatory:
| Name | ID |
| ---- | -- |
| Accessory's Pack: Diva's Gift | `2AC5D30890D75E7E061987E996833C807CED7C0253` |
| Accessory's Pack: Famitsu Special | `646ECC0C0C033417E47DE796103B3C035C09F9A453` |
| Accessory's Pack: Goddess's Gospel | `C90E72910539E9611579E174AC0A65EC9E0FEFC753` |
| DLC Bundle Pack | `58D2695DF8A6B290B161A2CF02C0839B1873EEF353` |
| Noel's Outfit: Ezio Auditore | `0876C8EC6714B20EF0653968143F43F23D82A3E953` |
| Noel's Outfit: N7 Armor | `05CB47C2270FF7554CF06FA45FFBD9BEB967BCC953` |
| Serah's Weapon: Seraphic Wing | `67B4355D2786D2C25DC747074331E34A9FE7C6B653` |
| Serah's Outfit: Style & Steel | `964BB3DE37549CFBED10D175F281D20B1C12BB2E53` |
| Serah's Outfit: N7 Armor | `D9F4772A042CF18484A4DA956836CB4A341B01E353` |

There were more DLCs released, but all of them are inside DLC Bundle Pack. If you will install them anyway, expect crash at boot.

DLC full file tree:
```
switch
└── fnxf_xiii-2
    └── dlcs
        ├── 2AC5D30890D75E7E061987E996833C807CED7C0253
            ├── identifier
            ├── filelist_p0010001img_e.x360.bin
            └── white_p0010001img_e.x360.bin
        ├── 646ECC0C0C033417E47DE796103B3C035C09F9A453
            ├── identifier
            ├── filelist_p0000028img_e.x360.bin
            └── white_p0000028img_e.x360.bin
        ├── C90E72910539E9611579E174AC0A65EC9E0FEFC753
            ├── identifier
            ├── filelist_p0010002img_e.x360.bin
            └── white_p0010002img_e.x360.bin
        ├── 58D2695DF8A6B290B161A2CF02C0839B1873EEF353
            ├── identifier
            ├── filelist_p0000071img_e.x360.bin
            ├── filelist_p0000071scr_e.x360.bin
            ├── white_p0000071img_e.x360.bin
            └── white_p0000071scr_e.x360.bin
        ├── 0876C8EC6714B20EF0653968143F43F23D82A3E953
            ├── identifier
            ├── filelist_p0000020img_e.x360.bin
            └── white_p0000020img_e.x360.bin
        ├── 05CB47C2270FF7554CF06FA45FFBD9BEB967BCC953
            ├── identifier
            ├── filelist_p0000018img_e.x360.bin
            └── white_p0000018img_e.x360.bin
        ├── 67B4355D2786D2C25DC747074331E34A9FE7C6B653
            ├── identifier
            ├── filelist_p0000021img_e.x360.bin
            └── white_p0000021img_e.x360.bin
        ├── 964BB3DE37549CFBED10D175F281D20B1C12BB2E53
            ├── identifier
            ├── filelist_p0000019img_e.x360.bin
            └── white_p0000019img_e.x360.bin
        └── D9F4772A042CF18484A4DA956836CB4A341B01E353
            ├── identifier
            ├── filelist_p0000017img_e.x360.bin
            └── white_p0000017img_e.x360.bin
```

The first start compiles the game's shaders (~19'000 default shaders + ~17'000 variant shaders + ~26'000 intermediaries) on the console, it takes about 2 hours. Game will push additional shaders via executable on first run, it is advised to go to gameplay part, immediately close game and boot game again. You should get additional 400 shaders precompiled.

## Language packs

The port can show the game in a language the Xbox 360 release does not have. A language pack is one zip file in `/switch/fnxf_xiii-2/lang` on the SD card (for example `lang/pl.zip`). Every pack there is listed in the settings menu's Language row. The pack replaces the game's texts, any text the pack does not have come from its base language. Nothing of the game's files is changed: the pack is applied as the game reads them.

What a pack holds (only `language.ini` is required):

- `language.ini`: the language's name as the menu shows it (`name`), the game's language under it (`base`: english, german, french, spanish or italian), `credits`, and in `[port]` the port's own texts (settings menu, shader compilation screen) in that language
- `texts/`: the game's texts
- `glyphs/`: letters the game's fonts lack, as pictures (`glyphs.ini`: which character each one replaces, a PNG per font size)
- `images/`: translated pictures (location titles, tutorials, the title logo...) in place of the game's textures (`images.ini`: which texture each PNG replaces, by a hash of its data)
- `layouts/`: changes to the interface's layouts, where a translated picture needs more room (`layouts.ini`)
- `achievements.toml`: the achievements' names and descriptions for the achievement popup and the settings menu

The tools in `tools/` make the parts of a pack from the game's files (extracted from the game's archives, for example with WhiteBinTools): `ztr_to_texts.py` (texts), `font_export.py` (the fonts' letters, to draw new ones), `texture_export.py` (textures as PNGs, with the lines of `images.ini`), `lang_image_parts.py` (a translated picture cut down to the parts that changed) and `layout_diff.py` (a translation's layout changes). Each one describes its use at its top. They were done based on Polish fantranslation for PC release, other fantranslations may have used different approach that will need additional code to support it.

## Included language packs

- Polish -  made from the fan translation by the CosmoFF group ([www.balamb.pl](https://www.balamb.pl)): Em and Robin, tests by Em, Arf, Noel, Papa Belzemond and korni, with technical help from Albeoris and Jindrich "Kruci" Tomek ([rk-translations.cz](https://www.rk-translations.cz)). It is converted from their PC (Steam) release 1.0.1 (12 February 2023): texts, the Polish letters of the fonts, translated pictures and layouts. The achievements, boot menu and shader compiler texts were made by Claude. The pack is in this repository with the translators' permission. Support the translators:<br>[!["Buy Me A Coffee"](https://www.buymeacoffee.com/assets/img/custom_images/orange_img.png)](https://buycoffee.to/ogrodbalamb)  [![Donate](https://img.shields.io/badge/Donate-PayPal-green.svg)](https://paypal.me/balambpl)

## Best performance

1. Build with `build_switch_batched.bat`, start it on the console and let the shader pre-pass finish.
2. Build with `pgo_generate_switch_batched.bat` and start `fnxf_xiii-2_pgo.nro` on the console.
3. Skip intro video, start new game, skip video after 15 seconds, play normally (skip video mid run) until you get second dialogue choices, then exit the game.
4. Copy the `run_*.fxpg` files from the SD card's `/switch/fnxf_xiii-2/pgo` to `pgo/` in the project's root.
5. Build with `pgo_use_switch_o3_lto_batched.bat`. The final NRO is `out/fnxf_xiii-2/fnxf_xiii-2_o3_lto.nro`.

## Third-party code

- [reNut](https://github.com/masterspike52/reNut): the project this one started from, and its renderer
- [renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base): optimization passes
- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) (`sdk/` is a fork of it), itself derived from [Xenia](https://github.com/xenia-project/xenia)
- [XenosRecomp](https://github.com/hedge-dev/XenosRecomp) (reblue's fork): shader translation (modified version is stored in this repository)
- [plume](https://github.com/renderbag/plume): the rendering back end (modified version is stored in this repository)
- [uam](https://github.com/devkitPro/uam), with Mesa's GLSL compiler: the deko3d shader compiler (modified version is stored in this repository)
- AMD FidelityFX Super Resolution 3.1 (modded version) and 1.0
- PowerPC instruction tests of [Xenia Canary](https://github.com/xenia-canary/xenia-canary)
- FFmpeg, fmt, spdlog, toml++, inja, nlohmann/json, CLI11, SIMDe, libmspack, o1heap, xxHash, zstd, stb, utfcpp,
  tiny-AES-c, aes_128, smol-v, volk, Vulkan-Headers, VulkanMemoryAllocator
- devkitPro's devkitA64, libnx and deko3d (not in this repository)

Each keeps its own licence in its folder.

## Thanks

- [@masterspike52](https://github.com/masterspike52) for reNut
- Tom Clay and the ReXGlue contributors
- the [@Xenia](https://github.com/xenia-project/xenia) and [@Xenia Canary](https://github.com/xenia-canary) teams
- [@hedge-dev](https://github.com/hedge-dev) for XenonRecomp and XenosRecomp
- [@renderbag](https://github.com/renderbag) for plume
- [@fincs](https://github.com/fincs) for deko3d and uam
- [@devkitPro](https://github.com/devkitPro) and switchbrew for devkitA64 and libnx
- [@StevenSND](https://github.com/StevensND) for the Horizon layer of the ReXGlue fork
- AMD for FidelityFX Super Resolution
- the CosmoFF group for the Polish translation
- Claude for porting this
