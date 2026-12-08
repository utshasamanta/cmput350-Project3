# Rift Runner

Rift Runner is a small CMPUT 350 SFML platformer built on the project's
Project 2 ECS engine. It reuses the Project 2 entity/component storage, input,
movement, gravity, collision, camera, map loading, and sound systems, then adds
a psychic projectile loop, combat sections, animation, scene states, shaders,
parallax, and hit particles. The setting and characters are original.
The Project 2 base is [utshasamanta/cmput350-Project2](https://github.com/utshasamanta/cmput350-Project2).

## Build and run

From the repository root:

```sh
cmake --preset debug
cmake --build build
./build/platformer/platformer
```

Resources default to `assets/`. To use another asset directory:

```sh
./build/platformer/platformer -path /path/to/assets
```

## Controls

- **A/D** or **Left/Right arrows:** move
- **Space:** jump (Project 2's Z jump remains available)
- **F:** psychic projectile after collecting the power core
- **E:** interact with the power core or an active rift
- **Enter:** start from the title screen
- **Escape:** pause or resume
- **C:** dash to escape enemies; the dash briefly prevents contact damage
- **R:** return to the spawn point
- **F1:** toggle collision-box debug drawing

Movement reads held keys. Jump, attack, interaction, and scene transitions
respond to a new key press. The power core must be collected before F has any
effect. Attacks use a four-frame one-shot player animation, spawn one six-frame
looping projectile on its third frame, and have a 30-frame (0.5-second at the
60 FPS game limit) cooldown. Projectiles travel horizontally, expire after a
configurable lifetime, and produce a blue/purple/white impact burst on enemy
collision.
Enemies do not spawn until the power core is collected; combat zones activate
as the powered player reaches them.

Normal enemies start with two hit points; the final boss starts with ten.
`GameBalance` in `platformer/GameComponents.h` contains the balance values.
Three combat zones close gates while their enemies are alive. Defeating the
boss activates the rift, which can then be entered with E.

## Implementation notes

- `engine/` retains Project 2's ECS and working platformer systems. The
  `SceneComponent` gates simulation while the menu and pause overlays remain
  renderable.
- `SpriteManager` registers frames from the shared sprite sheets. `SpriteSystem`
  uses SFML vertex arrays and groups adjacent compatible sprites by texture,
  shader, and layer while retaining stable order within each layer.
- The background map is drawn with three parallax rates. The psychic projectile
  and rift use separate fragment shaders registered by `ShaderManager`.
- `GameSystems.h` contains the small game-specific scene, attack, zone, enemy,
  collision, pickup, and UI systems. `GameTest` covers discrete scene input,
  the locked attack, single-projectile attacks, hit counts, and looping versus
  one-shot animations.

## Tests

```sh
./build/engine/ECSTest
./build/platformer/GameTest
```

AI-assisted changes and their behavior are documented in
[`docs/AI_IMPLEMENTATION_LOG.md`](docs/AI_IMPLEMENTATION_LOG.md).
