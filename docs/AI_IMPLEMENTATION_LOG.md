# AI implementation record

## Scope and prompt record

The implementation was requested as a continuation of the CMPUT 350 Project 2
repository, with discrete/continuous controls, a power-unlock pickup, an
animated psychic projectile, combat zones and a boss, parallax, shaders,
particles, and batched SFML rendering. The source-game characters, setting,
and branded food item were not generated; the implemented game uses original
names and placeholder art from the repository's generic sprite sheets.

The implementation prompt used for the code changes was:

> Use the existing CMPUT 350 Project 2 SFML/ECS code as the base. Build an
> original side-scrolling psychic platformer without replacing the ECS. Reuse
> the existing input, movement, collision, camera, resource, and map systems.
> Add Enter-to-start, Escape pause/resume, A/D and arrow movement, Space jump,
> F attack unlocked by an E-interactable power core, and E interaction with an
> activated rift. Add idle, running, jumping, taking-damage, and four-frame
> non-looping attack animations. Spawn one looping six-frame projectile on the
> attack's third frame, flip it with facing, move it horizontally, expire it
> after a limited lifetime, and enforce a configurable 0.5-second cooldown.
> Damage configurable two-hit normal enemies and a configurable ten-hit boss;
> destroy hit projectiles and play blue/purple/white particles. Add three
> gated combat zones, a separate pulsing rift shader, a projectile glow shader,
> parallax, shared SpriteManager atlas registration, and stable SFML vertex
> array batches by layer and shader. Keep the implementation student-readable,
> explain the behavior, and add focused tests.

Follow-up user prompt:

> wait so I keep dying as there is no way for me to escape the enemy

This follow-up made the inherited dash explicit in the HUD and made active dash
frames safe from enemy contact damage.

Additional follow-up user prompt:

> OK ENEMIES COME TOO SOON, MAYBE DONT HAVE ENEMIES UNTIL WE GET THE BOX OF EGGOS

The game's original-themed power core is retained; both the initial wave and
combat-zone enemy spawning now wait until the player unlocks powers.

## Generated and changed code

All generated/modified code is kept in the source files listed below; those
files are the canonical complete record of the generated implementation.

### Project 2 base restored from `utshasamanta/cmput350-Project2`

Source: [utshasamanta/cmput350-Project2 at commit
`9f7b8c808dd0d2b4fd0a0971ef302c278ee4af8c`](https://github.com/utshasamanta/cmput350-Project2/tree/9f7b8c808dd0d2b4fd0a0971ef302c278ee4af8c).

- `engine/EntityManager.h`, `engine/Entity.h`, and `engine/Component.h`:
  restore working entity/component storage and identity.
- `engine/ECSEngine.h`, `engine/InputComponent.h`, `engine/InputSystem.h`,
  `engine/Keyboard.h`, `engine/MovementSystem.h`, `engine/GravitySystem.h`,
  `engine/CollisionComponent.h`, `engine/CollisionSystem.h`, and
  `engine/CollisionLateSystem.h`: restore the Project 2 event loop, key-edge
  state, movement, jumping, gravity, collision resolution, and previous-frame
  collision data.
- `engine/CameraComponent.h`, `engine/CameraSystem.h`, `engine/WindowManager.h`,
  and `engine/WindowManager.cpp`: restore camera follow/shake and coordinate
  conversion.
- `engine/ScoreSystem.h`, `engine/SpawnComponent.h`, `engine/SpawnSystem.h`,
  `engine/SoundManager.h`, `engine/SoundManager.cpp`, `engine/SpriteManager.h`,
  `engine/SpriteManager.cpp`, `engine/SpriteSystem.h`, and `engine/EngineTest.cpp`:
  restore score, spawning, resource loading, rendering, and Project 2 checks.
- `platformer/main.cpp`, `assets/sky.map`, and `assets/world.map`: restore map
  loading and the working Project 2 game setup as the base for the new game.

### New or extended code

- `engine/SceneComponent.h`: shared scene mode and a helper that keeps gameplay
  systems stopped outside the playing scene.
- `engine/AnimationComponent.h` and `engine/AnimationSystem.h`: fixed-size
  registered animation clips with looping and one-shot playback.
- `engine/ShaderManager.h` and `engine/ShaderManager.cpp`: shared registration
  and uniform updates for SFML fragment shaders.
- `engine/SpriteComponent.h`, `engine/SpriteManager.h`,
  `engine/SpriteManager.cpp`, and `engine/SpriteSystem.h`: per-sprite layer,
  parallax, tint, flip, shader, and animation selection; vertex-array batching
  by atlas texture, shader, and stable layer order.
- `engine/InputSystem.h`: adds A/D and Space aliases without removing Project 2
  controls, and uses the shared dash interval/duration constants.
- `engine/InputComponent.h`: defines the dash timing constants shared by
  movement and game combat.
- `engine/MovementSystem.h`, `engine/GravitySystem.h`,
  `engine/CollisionSystem.h`, `engine/CollisionLateSystem.h`, and
  `engine/SpawnSystem.h`: skip simulation in menu/pause/win scenes.
- `platformer/GameComponents.h`: player, enemy, projectile, pickup, gate, combat
  zone, portal, particle, session, assets, and balancing data. The session no
  longer tracks the removed initial wave.
- `platformer/GameSystems.h`: scene input, attack timing, projectile hit tests,
  enemy movement/damage, power-gated enemy spawning, three gate-controlled
  zones, pickups, portal activation, particles, animation selection, dash-safe
  contact damage, and a bitmap-font overlay that shows the dash control.
- `platformer/main.cpp`: loads the Project 2 maps/resources, registers game
  frames and shaders, creates the original game entities, and registers systems.
- `assets/shaders/psychic_glow.frag` and `assets/shaders/portal_distortion.frag`:
  animated psychic glow and a separate pulsing rift effect.
- `platformer/GameTest.cpp`: tests scene transitions, locked attacks,
  single-shot behavior, enemy hit counts, dash-safe contact damage,
  power-gated enemy spawning, and looping/non-looping animations.
- `engine/CMakeLists.txt` and `platformer/CMakeLists.txt`: include the new
  components, systems, shader manager, and focused game test target.
- `.gitignore`: retain the map files needed to load the restored Project 2
  level while continuing to ignore linker map outputs elsewhere.
- `README.md`: documents controls, build/test commands, balancing, and the
  game-system behavior.

## Code behavior for review

- `SceneManagerSystem` uses current/previous key states to distinguish press
  edges. `IsGameplayActive` lets the existing Project 2 simulation systems
  continue rendering but stop updating while the title or pause overlay is
  active.
- `GameLogicSystem` ignores F until the power core is collected. A fresh F
  press starts the four-frame attack clip and cooldown; the third attack frame
  creates one projectile, guarded by `projectileSpawned`.
- Projectiles keep their facing direction, advance through six atlas frames,
  move horizontally through the existing movement system, and expire by frame
  count. Collision applies one hit, removes the projectile, and creates six
  short-lived particles. Enemy hit counts come from `GameBalance`.
- Pressing C dashes using the existing Project 2 movement system. During the
  six dash frames, enemy contact does not damage the player, and the gameplay
  overlay displays the dash control.
- The game waits for the power core before spawning enemies. Combat-zone
  triggers are gated by the power unlock, allowing the player to collect the
  core before combat begins.
- Entering each zone closes its two gates and creates its enemies. Clearing the
  zone opens the gates. The boss zone activates the rift, and E within range
  transitions to the win scene.
- `SpriteSystem` sorts by layer stably and only merges consecutive sprites
  sharing a texture and shader, so batching does not reorder sprites within a
  layer. Parallax sprites use three camera-relative rates.

## Validation record

- `cmake --preset debug`: passed.
- `cmake --build build -j 4`: passed.
- `./build/engine/ECSTest`: passed.
- `./build/platformer/GameTest`: passed, including atlas-frame bounds/shared
  texture checks, dash contact-damage behavior, power-gated enemy spawning, and
  loading both fragment shaders in an SFML graphics context.
