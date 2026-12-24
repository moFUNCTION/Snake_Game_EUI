# Coils.IO (C++ / raylib)

This is a single-player Snake game written in C++ using raylib for the graphics and sound. All textures (grass, rocks, apples, scales) and sound effects are generated in code, so there are no extra image or audio files to download.

The code is kept simple and sticks to what we took in C-CS111 as much as possible (functions, constants, if/switch, loops, arrays, and strings).

## What's in the game
- Single-player Snake with smooth movement and small animations (tongue, blinking eyes, mouth opening near food, and food bulges).
- 3 snake skins with live mini previews on the menu: Emerald Viper, Golden Python, and Crimson Coral.
- 3 speed settings: Easy, Normal, and Hard.
- Optional rock obstacles (`0`, `1`, `6`, or `12`).
- Normal apples (`+10`) and timed golden fruits (`+30`), plus combos when you eat quickly.
- High score saved automatically in `highscore.txt` (shown in the `BEST` badge on the menu and in the HUD).
- Built-in sound effects with a mute toggle button on the menu.

## Controls
- `W`, `A`, `S`, `D` or Arrow Keys — move
- `P` or `Space` — pause / resume
- `X` — end the current round
- `Enter` — hit Play on the menu / play again on game over

## Project files
- `main.cpp` — opens the window and runs the main game loop.
- `game_logic.h` / `game_logic.cpp` — game rules, movement, collisions, score, combos, and saving/loading `highscore.txt`.
- `game_assets.h` / `game_assets.cpp` — generates the textures and sound effects.
- `game_renderer.h` / `game_renderer.cpp` — draws the board, snake, HUD, menu, pause, and game-over screens.
- `lib/raylib/` — raylib is already put here (`include` and `lib` folders).
- `bin/Debug/raylib.dll` — needed next to `local.exe` when running.
- `local.cbp` — Code::Blocks project file.

## How to run in Code::Blocks

You don't need to install raylib because it's already inside the `lib\raylib\` folder.

1. Open `local.cbp` in Code::Blocks.
2. Make sure the target in the top toolbar is set to **Debug**.
3. Go to **Project → Build options...**, click **Debug** on the left, and make sure these three settings are set:

   In **Linker settings → Other linker options**:
   ```text
   -lraylibdll -lopengl32 -lgdi32 -lwinmm
   ```
   ![Linker settings in Code::Blocks](docs/codeblocks-linker-settings.png)

   In **Search directories → Compiler**:
   ```text
   lib\raylib\include
   ```
   ![Compiler search directory in Code::Blocks](docs/codeblocks-search-compiler.png)

   In **Search directories → Linker**:
   ```text
   lib\raylib\lib
   ```
   ![Linker search directory in Code::Blocks](docs/codeblocks-search-linker.png)

4. Press **OK** (and save the project if Code::Blocks asks).
5. Hit **F9** (or **Build → Build and run**).

Just don't delete `raylib.dll` from `bin\Debug\`, otherwise Windows will complain about a missing DLL when the game starts.
