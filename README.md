# Glimmerdeep PS Vita

A PlayStation Vita homebrew port of **Glimmerdeep** (16-bit top-down action roguelike), built with [VitaSDK](https://vitasdk.org) and [Wiistero](https://github.com/faqro/wiistero) for cross-play online co-op with the Phaser/browser version.

Port of [the original game built in Phaser](https://github.com/faqro/glimmerdeep), derived from the [Wii U port](https://github.com/faqro/glimmerdeep-wiiu) (itself derived from the [Wii port](https://github.com/faqro/glimmerdeep-wii)). Gameplay, content and online play match the Wii / Wii U versions; there are no pointer controls.

## Controls
All three gamepad layouts of the Phaser version are available. Pick one under **Settings > Controls** (it is used for solo and online play; in the local co-op party menu each player cycles theirs with Square / Triangle).

| Action | Twin-Stick | Bumper | Southpaw |
| --- | --- | --- | --- |
| Move / Aim | Left stick / Right stick | Left stick / Right stick | Right stick / Left stick |
| Attack | R2 or Square | R1 | L2 or Square |
| Secondary | L2 | Triangle | R2 |
| Dodge | Circle | L1 | Circle |
| Interact | Cross | Cross | Cross |
| Drop item | Triangle | Square | Triangle |
| Previous / next slot | L1 / R1 | L2 / R2 | L1 / R1 |
| Map | Select | Select | Select |
| Pause | Start | Start | Start |

The Vita has no L2 / R2 triggers: the **rear touch pad** stands in for them (left half = L2, right half = R2). On a PS TV, or with a paired DualShock, the real L2 / R2 buttons work and up to four controllers can join the local co-op party. Menus use the D-pad / left stick, Cross to select, Circle to go back, L / R to switch tabs and Square to open the team chat. The map and inventory are shown on the screen (map: Select).

Settings > Game > **Graphics** switches between HIGH (rasterised at 960x544) and FAST (480x272, doubled); HIGH falls back to FAST by itself when the Vita cannot keep up.

## Building
1. Generate assets (if regenerating `assets_gen/`):
   ```sh
   node tools/extract_phaser_assets.mjs
   node tools/extract_custom_skins.mjs   # optional: re-renders the 8 newer skin sheets (no Electron) into the extracted sprites/manifest
   python tools/pack_wii_assets.py
   ```
   The atlas is still packed in the GX tiled texture layout shared with the Wii port; the renderer untiles it at startup.
2. Wiistero: CMake downloads the pre-built `vita-armv7` pack of the `faqro/wiistero-homebrew` release `v0.27.0a10` (checked against the SHA-256 pinned in `CMakeLists.txt`; update `WIISTERO_TAG` and `WIISTERO_SHA256` together to change version). To use an unpacked local build instead, pass `-DWIISTERO_PACK_DIR=<pack>`:
   ```sh
   # in a checkout of wiistero-homebrew
   cmake -S . -B build-vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=toolchains/VitaToolchain.cmake -DCMAKE_BUILD_TYPE=Release
   cmake --build build-vita --target wiistero_pack     # -> build-vita/wiistero-core/pack/stage
   ```
3. Configure and build (VitaSDK installed, `VITASDK` set, CMake 3.21+; on Windows use a native CMake and Ninja, not the MSYS ones):
   ```sh
   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=cmake/VitaToolchain.cmake
   cmake --build build -j
   ```
   Output: `build/glimmerdeep.vpk` (Title ID `GLMD00001`).

## Running
- **PS Vita / PS TV**: install `glimmerdeep.vpk` with VitaShell (custom firmware required).
- **Vita3K** (0.2.1 or later, firmware installed): `Vita3K.exe --frontend sdl glimmerdeep.vpk`. The default keyboard mapping is X = Cross, C = Circle, Z = Square, V = Triangle, Q / E = L1 / R1, U / O = L2 / R2, Enter = Start, Right Shift = Select, WASD / IJKL = sticks.

Save data, the Wiistero identity key and the network log live in `ux0:data/glimmerdeep/` (`save.cfg`, `identity.key`, `net.log`, optional `net.cfg` and `cacert.pem`).

Not yet tested on real hardware; online play needs Wi-Fi and the PS button (suspend) drops the room connection, so rejoin after resuming.

## Releases
Publishing a GitHub Release runs [`.github/workflows/release.yml`](.github/workflows/release.yml), which builds `glimmerdeep.vpk` in the `vitasdk/vitasdk` container (Wiistero is the pinned pre-built v0.27.0a10 pack, downloaded during configure) and attaches it to the release.

**TURN relay for co-op.** To let players behind strict NATs connect, set the repository variable `TURN_CREDENTIALS_URL` (Settings > Secrets and variables > Actions > Variables) to the URL of the Phaser version's turn-credentials Worker (the value used for its `VITE_TURN_CREDENTIALS_URL`). The release workflow bakes only that URL into the build; the game fetches short-lived Cloudflare TURN credentials from it over HTTPS when co-op starts (`src/net/turn_credentials.cpp`) and adds them to the default STUN servers. If the variable is not set, or the Worker cannot be reached, co-op uses STUN only. For a local build, put `#define GD_TURN_CREDENTIALS_URL "https://your-worker.example/"` in `src/net/turn_config.hpp` (git-ignored).
