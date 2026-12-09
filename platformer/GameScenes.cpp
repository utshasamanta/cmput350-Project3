#include "GameScenes.h"

#include <fstream>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <limits>
#include <array>
#include <cmath>
#include <iostream>
#include <random>

#include "CameraSystem.h"
#include "CollisionComponent.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "ECSEngine.h"
#include "EntityManager.h"
#include "GravitySystem.h"
#include "AnimationComponent.h"
#include "AnimationSystem.h"
#include "GameComponents.h"
#include "GameSystems.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "MovementSystem.h"
#include "SceneComponent.h"
#include "SceneSystems.h"
#include "ScoreComponent.h"
#include "ScoreSystem.h"
#include "SpawnComponent.h"
#include "SpawnSystem.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"
#include "SpriteSystem.h"
#include "Staircases.h"

std::string gResourcePath = "assets/";

using SceneEntities = ECSEngine::EntityManager<GAME_COMPONENTS>;

struct TileDefinition {
    ECSEngine::SpriteID spriteID;
    ECSEngine::Rect collisionBounds;
};

float LoadMap(SceneEntities& entities, ECSEngine::SpriteManager& sprites,
              const std::string& path, const std::string& file,
              ECSEngine::SpriteID platformSprite) {
    std::ifstream input(path + file);

    if (!input) {
        throw std::runtime_error("Could not open map: " + path + file);
    }

    std::string word;
    int dictionaryType;

    input >> word >> dictionaryType;
    input.ignore(std::numeric_limits<std::streamsize>::max(), '\n');

    std::unordered_map<char, TileDefinition> tiles;

    std::string line;

    // Read dictionary definitions until the map header.
    while (std::getline(input, line)) {
        if (line.rfind("map ", 0) == 0) {
            break;
        }

        if (line.empty()) {
            continue;
        }

        std::istringstream entry(line);

        char symbol;
        std::string textureFile;

        float sourceX;
        float sourceY;
        float sourceWidth;
        float sourceHeight;

        entry >> symbol >> std::quoted(textureFile) >> sourceX >> sourceY >> sourceWidth >>
            sourceHeight;

        TileDefinition definition{};

        definition.spriteID = sprites.RegisterTexture(
            path + textureFile, {{sourceX, sourceY}, sourceWidth, sourceHeight}, 384U);

        if (dictionaryType == 2) {
            entry >> definition.collisionBounds.topLeft.x >> definition.collisionBounds.topLeft.y >>
                definition.collisionBounds.width >> definition.collisionBounds.height;
        }

        tiles[symbol] = definition;
    }

    // Parse:
    // map origin X Y tile W H size COLUMNS ROWS
    std::istringstream mapHeader(line);

    std::string mapWord;
    std::string originWord;
    std::string tileWord;
    std::string sizeWord;

    float originX;
    float originY;
    float tileWidth;
    float tileHeight;

    std::size_t mapWidth;
    std::size_t mapHeight;

    mapHeader >> mapWord >> originWord >> originX >> originY >> tileWord >> tileWidth >>
        tileHeight >> sizeWord >> mapWidth >> mapHeight;

    // Read the grid.
    for (std::size_t row = 0; row < mapHeight; ++row) {
        std::getline(input, line);

        for (std::size_t column = 0; column < mapWidth; ++column) {
            const char symbol = column < line.size() ? line[column] : '.';
            // Draw a run of '=' tiles as one platform with separate collision tiles.
            if (dictionaryType == 2 && symbol == '=') {
                const std::size_t startColumn = column;
                std::size_t endColumn = column;
                while (endColumn + 1 < mapWidth && endColumn + 1 < line.size() &&
                       line[endColumn + 1] == '=') {
                    ++endColumn;
                }

                const float x = originX + static_cast<float>(startColumn) * tileWidth;
                const float y = originY + static_cast<float>(row) * tileHeight;
                const float width =
                    static_cast<float>(endColumn - startColumn + 1) * tileWidth;
                constexpr float surfaceOffset = 32.0f;

                const auto platform = entities.CreateEntity("floating-platform-art");
                entities.AddComponent(platform, ECSEngine::LocationComponent{{x, y - surfaceOffset}});

                ECSEngine::SpriteComponent platformArt{
                    platformSprite, {{0.0f, 0.0f}, width, width / 2.0f}, true};
                platformArt.layer = 1;
                entities.AddComponent(platform, platformArt);

                for (std::size_t platformColumn = startColumn;
                     platformColumn <= endColumn; ++platformColumn) {
                    const float tileX = originX + static_cast<float>(platformColumn) * tileWidth;
                    const auto platformTile = entities.CreateEntity("floating-platform-collision");

                    entities.AddComponent(platformTile, ECSEngine::LocationComponent{{tileX, y}});

                    ECSEngine::CollisionComponent collision{};
                    collision.staticEntity = true;
                    collision.oneWay = true;
                    collision.collisionBox = {{0.0f, 0.0f}, tileWidth, 8.0f};

                    collision.previousCollisionBox = {
                        {tileX, y}, tileWidth, collision.collisionBox.height
                    };
                    entities.AddComponent(platformTile, collision);
                }

                column = endColumn;
                continue;
            }

            const auto tileIterator = tiles.find(symbol);

            // '.' and other undefined symbols are empty.
            if (tileIterator == tiles.end()) {
                continue;
            }

            const TileDefinition& tile = tileIterator->second;

            const float x = originX + column * tileWidth;
            const float y = originY + row * tileHeight;
            const auto entity = entities.CreateEntity(std::string("map-") + symbol);
            entities.AddComponent(entity, ECSEngine::LocationComponent{{x, y}});

            ECSEngine::SpriteComponent tileSprite{
                tile.spriteID, {{0.0f, 0.0f}, tileWidth, tileHeight}, true};

            if (dictionaryType == 1) {
                tileSprite.layer = row < 2 ? -24 : (row == 2 ? -23 : -22);
                tileSprite.parallaxFactor = row < 2 ? 0.12f : (row == 2 ? 0.3f : 0.48f);
                tileSprite.tint = sf::Color(130, 92, 130);
            } else {
                tileSprite.tint = sf::Color(125, 68, 82);
            }

            entities.AddComponent(entity, tileSprite);

            if (dictionaryType == 2) {
                ECSEngine::CollisionComponent collision{};

                collision.staticEntity = true;
                collision.doesDamage = symbol == 'x';
                collision.collisionBox = tile.collisionBounds;

                collision.previousCollisionBox = {
                    {x + tile.collisionBounds.topLeft.x, y + tile.collisionBounds.topLeft.y},
                    tile.collisionBounds.width,
                    tile.collisionBounds.height
                };

                entities.AddComponent(entity, collision);
            }
        }
    }

    return originY + static_cast<float>(mapHeight) * tileHeight;
}

// AI-assisted: register each frame as an atlas region. Adjacent frame edges
// use the same calculation so strips with uneven widths split cleanly.
template <std::size_t FrameCount>
std::array<ECSEngine::SpriteID, FrameCount> RegisterHorizontalStrip(
    ECSEngine::SpriteManager& sprites, const std::string& path, unsigned int width,
    unsigned int height) {
    std::array<ECSEngine::SpriteID, FrameCount> frames{};
    for (std::size_t frame = 0; frame < FrameCount; ++frame) {
        const auto left = static_cast<unsigned int>(frame) * width / FrameCount;
        const auto right = static_cast<unsigned int>(frame + 1) * width / FrameCount;
        const ECSEngine::Rect sourceRect{
            {static_cast<float>(left), 0.0f},
            static_cast<float>(right - left), static_cast<float>(height)};
        frames[frame] = sprites.RegisterTexture(path, sourceRect);
    }
    return frames;
}

Game::GameAssets RegisterGameAssets(ECSEngine::SpriteManager& sprites,
                                    ECSEngine::ShaderManager& shaders) {
    Game::GameAssets assets;
    assets.idleFrames = RegisterHorizontalStrip<4>(
        sprites, gResourcePath + "player/eleven_idle.png", 512, 128);
    assets.runningFrames = RegisterHorizontalStrip<6>(
        sprites, gResourcePath + "player/eleven_run.png", 768, 128);
    assets.jumpingFrames = RegisterHorizontalStrip<4>(
        sprites, gResourcePath + "player/eleven_jump.png", 512, 128);
    assets.attackFrames = RegisterHorizontalStrip<5>(
        sprites, gResourcePath + "player/eleven_attack.png", 640, 128);
    assets.damageFrames = RegisterHorizontalStrip<4>(
        sprites, gResourcePath + "player/eleven_hurt.png", 512, 128);

    assets.enemyRunFrames = RegisterHorizontalStrip<6>(
        sprites, gResourcePath + "enemies/Demogorgan Run Cycle.png", 2172, 724);
    assets.enemyDeathFrames = RegisterHorizontalStrip<5>(
        sprites, gResourcePath + "enemies/Demogorgan death.png", 1983, 793);
    assets.bossIdleFrames = RegisterHorizontalStrip<4>(
        sprites, gResourcePath + "enemies/vecna_idle.png", 768, 192);
    assets.bossAttackFrames = RegisterHorizontalStrip<5>(
        sprites, gResourcePath + "enemies/vecna_attack.png", 960, 192);
    assets.projectileFrames = RegisterHorizontalStrip<6>(
        sprites, gResourcePath + "effects/Telekinetic Energy Projectile Sprite Sheet-1.png",
        2172, 724);
    assets.impactFrames = RegisterHorizontalStrip<6>(
        sprites, gResourcePath + "effects/Neon Psychic Impact Sprite Sheet-3.png", 2172, 724);
    assets.portalFrames = RegisterHorizontalStrip<8>(
        sprites, gResourcePath + "effects/portal.png", 2172, 724);
    assets.backgroundLayers[0] = sprites.RegisterTexture(
        gResourcePath + "backgrounds/layer1_red_sky.png",
        {{0.0f, 0.0f}, 1536.0f, 512.0f}, 1024U);
    assets.backgroundLayers[1] = sprites.RegisterTexture(
        gResourcePath + "backgrounds/layer2_dead_forest.png",
        {{0.0f, 0.0f}, 1536.0f, 512.0f}, 1024U);
    assets.backgroundLayers[2] = sprites.RegisterTexture(
        gResourcePath + "backgrounds/layer3_foreground.png",
        {{0.0f, 0.0f}, 1536.0f, 512.0f}, 1024U);
    assets.platformSprite = sprites.RegisterTexture(
        gResourcePath + "environment/platform (1).png",
        {{0.0f, 0.0f}, 1774.0f, 887.0f}, 384U);
    assets.gateSprite = sprites.RegisterTexture(
        gResourcePath + "environment/gate (1).png",
        {{0.0f, 0.0f}, 443.0f, 1774.0f}, 384U);
    for (std::size_t frame = 0; frame < assets.vineSprites.size(); ++frame) {
        assets.vineSprites[frame] = sprites.RegisterTexture(
            gResourcePath + "environment/vines (1).png",
            {{static_cast<float>(frame) * 724.0f, 0.0f}, 724.0f, 724.0f}, 384U);
    }
    assets.sporeSprite = sprites.RegisterTexture(
        gResourcePath + "effects/Glowing Crimson Spore Sprite-5.png",
        {{0.0f, 0.0f}, 1261.0f, 1247.0f}, 384U);
    assets.powerCoreSprite = sprites.RegisterTexture(
        gResourcePath + "collectibles/Retro Eggo Waffles Box Sprite-1.png",
        {{0.0f, 0.0f}, 1254.0f, 1254.0f}, 384U);
    assets.walkieTalkieSprite = sprites.RegisterTexture(
        gResourcePath + "collectibles/Retro Pixel-Art Walkie-Talkie-2.png",
        {{0.0f, 0.0f}, 1254.0f, 1254.0f}, 384U);
    assets.firstAidSprite = sprites.RegisterTexture(
        gResourcePath + "collectibles/Vintage Pixel Art First-Aid Kit-3.png",
        {{0.0f, 0.0f}, 1254.0f, 1254.0f}, 384U);
    assets.compassSprite = sprites.RegisterTexture(
        gResourcePath + "collectibles/compass.png",
        {{0.0f, 0.0f}, 1254.0f, 1254.0f}, 384U);
    assets.terrainTop = sprites.RegisterTexture(gResourcePath + "environment/terrain_top.png",
        {{0.0f, 0.0f}, 64.0f, 64.0f});
    // AI-assisted: crop the root texture so the road stripe only appears at the top.
    assets.terrainBlock = sprites.RegisterTexture(gResourcePath + "environment/terrain_block.png",
        {{179.0f, 358.0f}, 896.0f, 896.0f}, 128U);
    assets.projectileShader = shaders.RegisterFragmentShader(
        gResourcePath + "shaders/psychic_glow.frag");
    // AI-assisted: the portal shader needs the atlas rectangle for the current frame.
    assets.portalShader = shaders.RegisterFragmentShader(
        gResourcePath + "shaders/portal_distortion.frag",
        ECSEngine::ShaderTextureMode::SpriteRegion);
    return assets;
}

ECSEngine::EntityID CreateGate(SceneEntities& entities,
                               ECSEngine::SpriteID spriteID, float x) {
    const auto id = entities.CreateEntity("gate");
    entities.AddComponent(id, ECSEngine::LocationComponent{{x, 0.0f}});
    ECSEngine::SpriteComponent sprite{
        spriteID, {{-32.0f, 0.0f}, 128.0f, 704.0f}, true};
    sprite.layer = 8;
    sprite.tint = sf::Color(255, 255, 255, 0);
    entities.AddComponent(id, sprite);
    entities.AddComponent(id, Game::GateComponent{false});
    return id;
}

void CreateCombatZone(SceneEntities& entities,
                      ECSEngine::SpriteID gateSprite, int zoneIndex,
                      float startX, float endX, bool bossZone,
                      int enemyCount, int waveCount) {
    const auto zoneID = entities.CreateEntity("combat-zone");
    const auto leftGate = CreateGate(entities, gateSprite, startX - 96.0f);
    const auto rightGate = CreateGate(entities, gateSprite, endX - 32.0f);
    entities.AddComponent(zoneID, Game::CombatZoneComponent{
                                      startX, endX, leftGate, rightGate, zoneIndex,
                                      0, false, false, bossZone, 0, 0,
                                      enemyCount, waveCount});
}

void CreateParallaxLayers(SceneEntities& entities,
                          const Game::GameAssets& assets) {
    constexpr std::array<float, 3> factors{0.2f, 0.5f, 0.8f};
    constexpr std::array<int, 3> layers{-30, -29, -28};
    constexpr float tileWidth = 2304.0f;
    for (std::size_t layer = 0; layer < factors.size(); ++layer) {
        for (int repeat = -2; repeat <= 4; ++repeat) {
            const auto id = entities.CreateEntity("parallax-background");
            entities.AddComponent(id, ECSEngine::LocationComponent{
                {static_cast<float>(repeat) * tileWidth, 640.0f * factors[layer] - 384.0f}});
            ECSEngine::SpriteComponent sprite{
                assets.backgroundLayers[layer], {{0.0f, 0.0f}, tileWidth, 768.0f}, true};
            sprite.layer = layers[layer];
            sprite.parallaxFactor = factors[layer];
            entities.AddComponent(id, sprite);
        }
    }
}

void CreateEnvironmentArt(SceneEntities& entities,
                          const Game::GameAssets& assets) {
    const std::array<ECSEngine::Point2D, 5> vinePositions{{
        {180.0f, 380.0f}, {420.0f, 500.0f}, {1850.0f, 355.0f},
        {2510.0f, 420.0f}, {3400.0f, 340.0f}}};
    for (std::size_t index = 0; index < vinePositions.size(); ++index) {
        const auto id = entities.CreateEntity("decorative-vines");
        entities.AddComponent(id, ECSEngine::LocationComponent{vinePositions[index]});
        ECSEngine::SpriteComponent sprite{
            assets.vineSprites[index % assets.vineSprites.size()],
            {{0.0f, 0.0f}, 240.0f, 240.0f}, true};
        sprite.layer = -2;
        entities.AddComponent(id, sprite);
    }
}

ECSEngine::EntityID CreateCollectible(
    SceneEntities& entities, const std::string& name,
    ECSEngine::SpriteID spriteID, Game::CollectibleKind kind,
    ECSEngine::Point2D position, float phase) {
    const auto id = entities.CreateEntity(name);
    entities.AddComponent(id, ECSEngine::LocationComponent{position});
    ECSEngine::SpriteComponent sprite{
        spriteID, {{0.0f, 0.0f}, 64.0f, 64.0f}, true};
    sprite.layer = 6;
    entities.AddComponent(id, sprite);
    entities.AddComponent(id, Game::CollectibleComponent{kind, position.y, phase});
    return id;
}

void CreateSpores(SceneEntities& entities,
                  const Game::GameAssets& assets) {
    std::mt19937 generator(350);
    std::uniform_real_distribution<float> xPosition(0.0f, 4500.0f);
    std::uniform_real_distribution<float> yPosition(100.0f, 740.0f);
    std::uniform_real_distribution<float> size(10.0f, 24.0f);
    std::uniform_real_distribution<float> phase(0.0f, 100.0f);
    std::uniform_real_distribution<float> drift(-0.2f, 0.2f);
    std::uniform_int_distribution<int> lifetime(180, 600);
    std::uniform_int_distribution<int> alpha(90, 190);
    for (int index = 0; index < 36; ++index) {
        const auto id = entities.CreateEntity("upside-down-spore");
        const float baseY = yPosition(generator);
        const float animationPhase = phase(generator);
        const int life = lifetime(generator);
        entities.AddComponent(id, ECSEngine::LocationComponent{
            {xPosition(generator), baseY}});
        ECSEngine::SpriteComponent sprite{
            assets.sporeSprite,
            {{0.0f, 0.0f}, size(generator), size(generator)}, true};
        sprite.layer = -10;
        sprite.tint = sf::Color(220, 180, 255,
                                static_cast<std::uint8_t>(alpha(generator)));
        entities.AddComponent(id, sprite);
        entities.AddComponent(id, Game::SporeComponent{
            animationPhase, drift(generator), baseY, life, life});
    }
}

void CreateGrabber(SceneEntities& entities,
                   const Game::GameAssets& assets) {
    const auto id = entities.CreateEntity("grabber");
    entities.AddComponent(id, ECSEngine::LocationComponent{{576.0f, 684.0f}});
    ECSEngine::SpriteComponent sprite{
        assets.vineSprites[0], {{0.0f, 0.0f}, 64.0f, 128.0f}, true};
    sprite.layer = 4;
    sprite.tint = sf::Color(190, 70, 95);
    entities.AddComponent(id, sprite);
    entities.AddComponent(id, Game::GrabberComponent{});
}

std::shared_ptr<Game::Scene> CreatePauseScene(Game::EngineView& engine) {
    auto scene = engine.MakeScene();
    auto& entities = scene->GetEntityManager();
    const auto input = entities.CreateEntity("pause-input");
    entities.AddComponent(input, ECSEngine::InputComponent{input});
    scene->GetSystemManager().AddSystem(
        std::make_unique<Game::PauseSystem<GAME_COMPONENTS>>());
    return scene;
}

// AI-assisted cleanup: keep entity setup separate from the scene layout.
ECSEngine::EntityID CreatePlayer(SceneEntities& entities, const Game::GameAssets& assets,
                               ECSEngine::Point2D playerStart) {
    const auto player = entities.CreateEntity("player");
    entities.AddComponent(player, ECSEngine::LocationComponent{playerStart});
    entities.AddComponent(player, ECSEngine::MovementComponent{{0.0f, 0.0f}});
    ECSEngine::SpriteComponent playerSprite{
        assets.idleFrames[0], {{0.0f, 4.0f}, 128.0f, 128.0f}, true};
    playerSprite.layer = 10;
    entities.AddComponent(player, playerSprite);
    entities.AddComponent(player, ECSEngine::GravityComponent{{0.0f, 1.0f}});

    ECSEngine::CollisionComponent playerCollision{};
    playerCollision.staticEntity = false;
    playerCollision.doesDamage = false;
    const ECSEngine::Rect hitbox{{40.0f, 25.0f}, 48.0f, 95.0f};
    playerCollision.collisionBox = hitbox;
    playerCollision.previousCollisionBox = {
        {
            playerStart.x + hitbox.topLeft.x,
            playerStart.y + hitbox.topLeft.y
        },
        hitbox.width,
        hitbox.height
    };

    entities.AddComponent(player, playerCollision);
    entities.AddComponent(player, ECSEngine::InputComponent{player});
    entities.AddComponent(player, ECSEngine::RespawnComponent{playerStart});
    entities.AddComponent(player, ECSEngine::CameraFollower{player});
    entities.AddComponent(player, Game::PlayerComponent{});
    entities.AddComponent(player, ECSEngine::AnimationComponent{});
    Game::SetAnimation(entities, player, assets, Game::AnimationState::Idle, true);
    return player;
}

// AI-assisted refactor of the portal setup. Its animation stays paused until it opens.
ECSEngine::EntityID CreatePortal(SceneEntities& entities, const Game::GameAssets& assets) {
    const auto portal = entities.CreateEntity("rift-portal");
    entities.AddComponent(portal, ECSEngine::LocationComponent{{3860.0f, 468.0f}});
    ECSEngine::SpriteComponent portalSprite{
        assets.portalFrames[0], {{0.0f, 0.0f}, 160.0f, 428.0f}, true};
    portalSprite.layer = 4;
    portalSprite.shaderID = assets.portalShader;
    portalSprite.tint = sf::Color(255, 255, 255, 90);
    entities.AddComponent(portal, portalSprite);
    ECSEngine::AnimationComponent portalAnimation;
    std::copy(assets.portalFrames.begin(), assets.portalFrames.end(),
              portalAnimation.frames.begin());
    portalAnimation.frameCount = assets.portalFrames.size();
    portalAnimation.ticksPerFrame = 5;
    portalAnimation.loop = true;
    portalAnimation.playing = false;
    entities.AddComponent(portal, portalAnimation);
    entities.AddComponent(portal, Game::PortalComponent{false});
    return portal;
}

std::shared_ptr<Game::Scene> CreateGameScene(Game::EngineView& engine) {
    auto scene = engine.MakeScene();
    auto& systems = scene->GetSystemManager();
    auto& entities = scene->GetEntityManager();
    auto& sprites = scene->GetSpriteManager();
    auto& shaders = scene->GetShaderManager();
    auto& sounds = scene->GetSoundManager();

    scene->GetWindowManager().GetWindow()->setFramerateLimit(60);

    sounds.RegisterSound(gResourcePath + "sfx_jump.ogg", "jumpSmall");
    sounds.RegisterSound(gResourcePath + "sfx_jump-high.ogg", "jumpLong");
    sounds.RegisterSound(gResourcePath + "laserLarge_000.ogg", "dash");
    sounds.RegisterSound(gResourcePath + "footstep_grass_003.ogg", "land");
    sounds.RegisterSound(gResourcePath + "sfx_gem.ogg", "collect");
    sounds.RegisterSound(gResourcePath + "footstep_snow_001.ogg", "wall");
    sounds.RegisterSound(gResourcePath + "nearportal.ogg", "nearportal");
    sounds.RegisterSound(
        gResourcePath + "Stranger_Things_-_Stranger_Things_-_Original_Soundtrack_Vol._1_(mp3.pm).ogg",
        "backgroundMusic");
    auto& backgroundMusic = sounds.GetSound("backgroundMusic");
    backgroundMusic.setLooping(true);
    backgroundMusic.setVolume(20.f);
    backgroundMusic.play();

    auto assets = RegisterGameAssets(sprites, shaders);
    // Load the custom environment map; the sky map used the professor's art.
    const float mapBottom =
        LoadMap(entities, sprites, gResourcePath, "world.map", assets.platformSprite);
    // AI-assisted: pack the 128x256 vine cells after the larger sheets and map tiles.
    assets.vineIdleFrames = RegisterHorizontalStrip<4>(
        sprites, gResourcePath + "enemies/vine_idle.png", 512, 256);
    assets.vineAttackFrames = RegisterHorizontalStrip<6>(
        sprites, gResourcePath + "enemies/vine_attack.png", 768, 256);
    assets.vineDeathFrames = RegisterHorizontalStrip<5>(
        sprites, gResourcePath + "enemies/vine_death.png", 640, 256);
    sprites.Finalize();

    const Game::GameBalance balance;
    for (const auto& stairs : Game::kStaircases) {
        Game::CreateStaircase(entities, assets, balance, stairs);
    }

    CreateParallaxLayers(entities, assets);
    CreateEnvironmentArt(entities, assets);
    CreateSpores(entities, assets);

    const auto player = CreatePlayer(entities, assets, {128.0f, 584.0f});

    const auto snack = CreateCollectible(
        entities, "eggo-box", assets.powerCoreSprite,
        Game::CollectibleKind::PowerCore, {1664.0f, 256.0f}, 0.3f);
    CreateCollectible(entities, "first-aid-kit", assets.firstAidSprite,
                      Game::CollectibleKind::FirstAid, {1600.0f, 632.0f}, 3.2f);
    CreateCollectible(entities, "compass", assets.compassSprite,
                      Game::CollectibleKind::Compass, {2752.0f, 256.0f}, 4.1f);
    CreateCollectible(entities, "boss-first-aid", assets.firstAidSprite,
                      Game::CollectibleKind::FirstAid, {3456.0f, 384.0f}, 5.0f);

    CreateCombatZone(entities, assets.gateSprite, 0, 1024.0f, 2048.0f, false, 2, 1);
    CreateCombatZone(entities, assets.gateSprite, 1, 2048.0f, 3072.0f, false, 3, 1);
    CreateCombatZone(entities, assets.gateSprite, 2, 3072.0f, 4096.0f, true, 1, 1);

    const auto portal = CreatePortal(entities, assets);

    const auto session = entities.CreateEntity("game-session");
    entities.AddComponent(
        session, ECSEngine::SceneComponent{ECSEngine::SceneMode::Playing});
    // A lower camera center places the level slightly lower on the screen.
    const ECSEngine::Point2D cameraStart{512.0f, 576.0f};
    const auto camera = entities.CreateEntity("camera");
    entities.AddComponent(camera, ECSEngine::CameraComponent{
        cameraStart, 1.0f,
        {{102.4f, 0.0f}, 819.2f, 768.0f},
        {{307.2f, 0.0f}, 409.6f, 768.0f}, 0.08f,
        0.0f, 4096.0f});
    entities.AddComponent(camera, ECSEngine::CameraShake{0, {0.0f, 0.0f}});

    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    sessionData.powerSnack = snack;
    sessionData.portal = portal;
    sessionData.fallRespawnY = mapBottom;
    sessionData.camera = camera;
    sessionData.cameraStart = cameraStart;
    entities.AddComponent(session, sessionData);

    const auto showPause = [](Game::EngineView* engineView) {
        engineView->AddScene(CreatePauseScene(*engineView));
    };

    systems.AddSystem(std::make_unique<Game::GameSceneSystem<GAME_COMPONENTS>>(showPause));
    systems.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::InputSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::GravitySystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::MovementSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::CollisionSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::AnimationSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<Game::GameLogicSystem<GAME_COMPONENTS>>(assets, balance));
    // AI-assisted: update the camera after gameplay can reset its position on respawn.
    systems.AddSystem(std::make_unique<ECSEngine::CameraSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpriteSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<ECSEngine::SpawnSystem<GAME_COMPONENTS>>());
    systems.AddSystem(std::make_unique<Game::OverlaySystem<GAME_COMPONENTS>>());

    return scene;
}

std::shared_ptr<Game::Scene> Game::CreateStartMenuScene(
    Game::EngineView& engine, const std::string& resourcePath) {
    gResourcePath = resourcePath;
    auto scene = engine.MakeScene();
    auto& entities = scene->GetEntityManager();
    const auto input = entities.CreateEntity("start-menu-input");
    entities.AddComponent(input, ECSEngine::InputComponent{input});

    const auto startGame = [](Game::EngineView* engineView) {
        engineView->AddScene(CreateGameScene(*engineView));
    };
    scene->GetSystemManager().AddSystem(
        std::make_unique<Game::StartMenuSystem<GAME_COMPONENTS>>(startGame));
    return scene;
}
