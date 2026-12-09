## Game Overview

Eleven wakes up in the Upside Down without her telekinetic powers. Trapped in UPSIDE DOWN she must navigate dangerous terrain, climb platforms, avoid attacking vines and escape Demogorgons and Vecna until she finds a box of Eggos that restores her powers.

With her powers restored, Eleven can fight back against the Demogorgons. She must defeat the enemies blocking her path and continue exploring the Upside Down until she encounters Vecna.

After defeating Vecna, Eleven opens a portal back to Hawkins. She must approach the portal and press E to escape the Upside Down and complete the game.

## Game Implementation

The game is a 2D side-scrolling action-platformer featuring custom pixel-art sprites, animated characters, telekinetic combat, parallax backgrounds, shaders, particle effects and collectible items.

The level combines `assets/world.map` with the staircase terrain defined in `platformer/Staircases.h`. Each solid terrain column uses a single collision rectangle and repeated 64-unit tiles. One-way platforms allow Eleven to climb out of gaps.

The vine enemies remain anchored to the ground and flash red before attacking. Their hitboxes extend and retract in sync with their animations. Players must time their jumps carefully to avoid being caught. Getting hit by an extended vine sends Eleven back to her starting position.

## Build and run

From the repository root, use CMake 3.28 or later.

    cmake --preset debug
    cmake --build build
    ./build/platformer/platformer

## Controls

- Enter — Start the game from the main menu or return after winning
- Esc — Exit from the main menu
- A/D or Left/Right — Move
- Space or Z — Jump
- Down — Drop through one-way platforms
- C — Dash
- F — Use telekinetic powers after collecting Eggos
- E — Interact with the portal
- R — Respawn at the starting point during gameplay and reset unfinished combat encounters
- Esc — Pause during gameplay
- R — Resume from the pause menu
- Esc — Return to the main menu from the pause menu

## Build and Testing

CMake copies the assets directory into build/assets/ during configuration.

The game was successfully built and tested on macOS.

## Team Contributions

**Utsha Samanta (utshasamanta)**
- Developed the ECS engine and resource managers.
- Implemented the scene architecture and scene management.
- Developed the main menu, gameplay and pause scene infrastructure.
- Implemented staircase terrain and vine enemies.

**Raiyana Rahman (raiyana2)**
- Developed the gameplay mechanics, input handling and combat.
- Designed the level, platforming obstacles and enemy encounters.
- Integrated custom sprites, animations, backgrounds and sound effects.
- Implemented staircase terrain, vine enemies and respawn mechanics.
- Worked on rendering improvements and gameplay integration.

## Engine APIs and Resource Management

- **SceneView:** Provides access to scene-specific managers. References remain valid while the scene exists.
- **EngineView:** Handles scene creation, addition and removal. Only the top scene runs, allowing gameplay to pause when the pause scene is active.
- **SystemManager:** Owns registered systems and executes them in registration order.
- **EntityManager:** Manages entities and components. Entity IDs are local to each manager. Component references should be retrieved again after storage changes.
- **SpriteManager:** Registers sprites and animation frames into a single shared texture atlas. Registered resources remain valid for the manager's lifetime after finalization.
- **SpriteSystem:** Renders sprites using vertex arrays and batches sprites with compatible shader settings while preserving layer order.
- **ShaderManager:** Loads and manages shaders, including effects that require individual sprite-region coordinates within the atlas.
- **SoundManager:** Owns registered sound buffers and sound instances. Sounds can be retrieved by name.
- **WindowManager:** Manages the shared SFML window, camera settings, coordinate transformations and viewport resizing.

## Potential Bonus: Complex Shaders

The portal shader creates animated waves and radial distortion while sampling the correct sprite region from the shared atlas. The psychic-power shader adds a pulsing blue-purple glow to projectiles and impact effects. These shaders make important gameplay objects easier to recognize while improving the atmosphere.

## Resources and AI Usage

The project uses the CMPUT 350 starter code and SFML 3.1.0. The setting, characters and custom sprites draw inspiration from the Netflix series *Stranger Things*. We generated the custom sprites by prompting ChatGPT.

OpenAI Codex was used during development to help refactor the engine into scenes, organize gameplay systems, debug menu input, respawning and combat gates, and review the sprite-atlas and shader integration. It also helped improve comments and project documentation. The team reviewed, tested and adjusted all suggested changes to fit the existing engine. For more details and the exact prompts used, see [AI-LOG.TXT](AI-LOG.TXT).

## Reflection

The shared texture atlas allowed us to render multiple sprites efficiently using vertex arrays. One challenge was adapting the portal shader to sample only its own animation frame within the atlas. We also encountered texture packing issues when adding the vine animations, which were resolved by adjusting the asset registration order.

Gameplay testing helped us verify staircase jumps, collision detection, vine attack timing and projectile damage. AI assistance was useful for identifying bugs and suggesting solutions, although the generated code required review, testing and adjustments to fit our existing engine architecture.
