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
#include "ScoreComponent.h"
#include "ScoreSystem.h"
#include "SpawnComponent.h"
#include "SpawnSystem.h"
#include "SpriteComponent.h"
#include "SpriteManager.h"
#include "SpriteSystem.h"

std::string gResourcePath = "assets/";
#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,     \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,     \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent,        \
        ECSEngine::AnimationComponent, ECSEngine::SceneComponent, Game::PlayerComponent,        \
        Game::EnemyComponent, Game::ProjectileComponent, Game::CollectibleComponent,            \
        Game::GateComponent, Game::CombatZoneComponent, Game::PortalComponent,                  \
        Game::ParticleComponent, Game::SporeComponent, Game::GameSessionComponent
using Engine = ECSEngine::ECSEngine<COMPONENTS>;

struct TileDefinition {
    ECSEngine::SpriteID spriteID;
    ECSEngine::Rect spriteBounds;
    ECSEngine::Rect collisionBounds;
};

// AI-assisted: return the map's lower edge for fall respawns.
float LoadMap(ECSEngine::EntityManager<COMPONENTS>& entities,
              ECSEngine::SpriteManager& sprites,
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

        definition.spriteBounds = {{0.0f, 0.0f}, sourceWidth, sourceHeight};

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
                entities.AddComponent(platform, ECSEngine::LocationComponent{
                    {x, y - surfaceOffset}});
                ECSEngine::SpriteComponent platformSpriteComponent{
                    platformSprite, {{0.0f, 0.0f}, width, width / 2.0f}, true};
                platformSpriteComponent.layer = 1;
                entities.AddComponent(platform, platformSpriteComponent);

                for (std::size_t platformColumn = startColumn;
                     platformColumn <= endColumn; ++platformColumn) {
                    const float tileX =
                        originX + static_cast<float>(platformColumn) * tileWidth;
                    const auto platformTile =
                        entities.CreateEntity("floating-platform-collision");
                    entities.AddComponent(platformTile,
                                          ECSEngine::LocationComponent{{tileX, y}});
                    ECSEngine::CollisionComponent collision{};
                    collision.staticEntity = true;
                    collision.oneWay = true;
                    collision.collisionBox = {{0.0f, 0.0f}, tileWidth, 8.0f};
                    collision.previousCollisionBox = {
                        {tileX, y}, tileWidth, collision.collisionBox.height};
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

template <std::size_t FrameCount>
std::array<ECSEngine::SpriteID, FrameCount> RegisterHorizontalStrip(
    ECSEngine::SpriteManager& sprites, const std::string& path, unsigned int width,
    unsigned int height) {
    std::array<ECSEngine::SpriteID, FrameCount> frames{};
    for (std::size_t frame = 0; frame < FrameCount; ++frame) {
        const auto left = static_cast<unsigned int>(frame) * width / FrameCount;
        const auto right = static_cast<unsigned int>(frame + 1) * width / FrameCount;
        frames[frame] = sprites.RegisterTexture(
            path, {{static_cast<float>(left), 0.0f}, static_cast<float>(right - left),
                   static_cast<float>(height)});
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
    assets.groundSprite = sprites.RegisterTexture(
        gResourcePath + "environment/ground (1).png",
        {{0.0f, 0.0f}, 1254.0f, 1254.0f}, 384U);
    assets.platformSprite = sprites.RegisterTexture(
        gResourcePath + "environment/platform (1).png",
        {{0.0f, 0.0f}, 1774.0f, 887.0f}, 384U);
    assets.gateSprite = sprites.RegisterTexture(
        gResourcePath + "environment/gate (1).png",
        {{0.0f, 0.0f}, 887.0f, 1774.0f}, 384U);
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
    assets.projectileShader = shaders.RegisterFragmentShader(
        gResourcePath + "shaders/psychic_glow.frag");
    // AI-assisted: give the portal shader the atlas bounds of its current animation frame.
    assets.portalShader = shaders.RegisterFragmentShader(
        gResourcePath + "shaders/portal_distortion.frag", ECSEngine::ShaderTextureMode::SpriteRegion);
    return assets;
}

ECSEngine::EntityID CreateGate(ECSEngine::EntityManager<COMPONENTS>& entities,
                               ECSEngine::SpriteID spriteID, float x) {
    const auto id = entities.CreateEntity("gate");
    entities.AddComponent(id, ECSEngine::LocationComponent{{x, 576.0f}});
    ECSEngine::SpriteComponent sprite{spriteID, {{-32.0f, 0.0f}, 128.0f, 256.0f}, true};
    sprite.layer = 3;
    sprite.tint = sf::Color(255, 255, 255, 0);
    entities.AddComponent(id, sprite);
    entities.AddComponent(id, Game::GateComponent{false});
    return id;
}

void CreateCombatZone(ECSEngine::EntityManager<COMPONENTS>& entities,
                      ECSEngine::SpriteID gateSprite, int zoneIndex,
                      float startX, float endX, bool bossZone) {
    const auto zoneID = entities.CreateEntity("combat-zone");
    const auto leftGate = CreateGate(entities, gateSprite, startX - 32.0f);
    const auto rightGate = CreateGate(entities, gateSprite, endX - 32.0f);
    entities.AddComponent(zoneID, Game::CombatZoneComponent{
                                      startX, endX, leftGate, rightGate, zoneIndex,
                                      0, false, false, bossZone});
}

void CreateParallaxLayers(ECSEngine::EntityManager<COMPONENTS>& entities,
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

void CreateEnvironmentArt(ECSEngine::EntityManager<COMPONENTS>& entities,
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
    ECSEngine::EntityManager<COMPONENTS>& entities, const std::string& name,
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

void CreateSpores(ECSEngine::EntityManager<COMPONENTS>& entities,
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

std::shared_ptr<ECSEngine::SceneView<COMPONENTS>> CreatePauseScene(
    ECSEngine::EngineView<COMPONENTS>& engine) {
    auto scene = engine.MakeScene();
    auto& entities = scene->GetEntityManager();
    const auto input = entities.CreateEntity("pause-input");
    entities.AddComponent(input, ECSEngine::InputComponent{input});
    scene->GetSystemManager().AddSystem(
        std::make_unique<Game::PauseSystem<COMPONENTS>>());
    return scene;
}

std::shared_ptr<ECSEngine::SceneView<COMPONENTS>> CreateGameScene(
    ECSEngine::EngineView<COMPONENTS>& engine) {
    auto scene = engine.MakeScene();
    auto& sm = scene->GetSystemManager();
    auto& entityManager = scene->GetEntityManager();
    auto& sprites = scene->GetSpriteManager();
    auto& shaders = scene->GetShaderManager();
    auto& sounds = scene->GetSoundManager();

    auto window = scene->GetWindowManager().GetWindow();
    window->setFramerateLimit(60);
    window->setKeyRepeatEnabled(false);

    sounds.RegisterSound(gResourcePath + "sfx_jump.ogg", "jumpSmall");
    sounds.RegisterSound(gResourcePath + "sfx_jump-high.ogg", "jumpLong");
    sounds.RegisterSound(gResourcePath + "laserLarge_000.ogg", "dash");
    sounds.RegisterSound(gResourcePath + "footstep_grass_003.ogg", "land");
    sounds.RegisterSound(gResourcePath + "sfx_gem.ogg", "collect");
    sounds.RegisterSound(gResourcePath + "footstep_snow_001.ogg", "wall");
    sounds.RegisterSound(gResourcePath + "nearportal.ogg", "nearportal");
    sounds.RegisterSound(gResourcePath + "Stranger_Things_-_Stranger_Things_-_Original_Soundtrack_Vol._1_(mp3.pm).ogg", "backgroundMusic");
    sounds.GetSound("backgroundMusic").setLooping(true);
    sounds.GetSound("backgroundMusic").setVolume(20.f);
    sounds.GetSound("backgroundMusic").play();

    auto assets = RegisterGameAssets(sprites, shaders);
    // Load the custom environment map; the sky map used the professor's art.
    const float mapBottom =
        LoadMap(entityManager, sprites, gResourcePath, "world.map", assets.platformSprite);
    sprites.Finalize();

    CreateParallaxLayers(entityManager, assets);
    CreateEnvironmentArt(entityManager, assets);
    CreateSpores(entityManager, assets);

    // AI-assisted: use the same starting coordinates for spawning and falling.
    const ECSEngine::Point2D playerStart{700.0f, 520.0f};
    auto player = entityManager.CreateEntity("player");
    entityManager.AddComponent(player, ECSEngine::LocationComponent{playerStart});
    entityManager.AddComponent(player, ECSEngine::MovementComponent{{0.0f, 0.0f}});
    ECSEngine::SpriteComponent playerSprite{
        assets.idleFrames[0], {{0.0f, 0.0f}, 128.0f, 128.0f}, true};
    playerSprite.layer = 10;
    entityManager.AddComponent(player, playerSprite);
    entityManager.AddComponent(player, ECSEngine::GravityComponent{{0.0f, 1.0f}});

    ECSEngine::CollisionComponent playerCollision{};
    playerCollision.staticEntity = false;
    playerCollision.doesDamage = false;
    playerCollision.collisionBox = {{40.0f, 25.0f}, 48.0f, 95.0f};
    playerCollision.previousCollisionBox = {
        {
            playerStart.x + playerCollision.collisionBox.topLeft.x,
            playerStart.y + playerCollision.collisionBox.topLeft.y
        },
        playerCollision.collisionBox.width,
        playerCollision.collisionBox.height
    };

    entityManager.AddComponent(player, playerCollision);
    entityManager.AddComponent(player, ECSEngine::InputComponent{player});
    entityManager.AddComponent(player, ECSEngine::RespawnComponent{playerStart});
    entityManager.AddComponent(player, ECSEngine::CameraFollower{player});
    entityManager.AddComponent(player, Game::PlayerComponent{});
    entityManager.AddComponent(player, ECSEngine::AnimationComponent{});
    Game::SetAnimation(entityManager, player, assets, Game::AnimationState::Idle, true);

    const auto snack = CreateCollectible(
        entityManager, "eggo-box", assets.powerCoreSprite,
        Game::CollectibleKind::PowerCore, {930.0f, 568.0f}, 0.3f);
    CreateCollectible(entityManager, "walkie-talkie", assets.walkieTalkieSprite,
                      Game::CollectibleKind::WalkieTalkie, {2260.0f, 449.0f}, 1.8f);
    CreateCollectible(entityManager, "first-aid-kit", assets.firstAidSprite,
                      Game::CollectibleKind::FirstAid, {1500.0f, 385.0f}, 3.2f);
    CreateCollectible(entityManager, "compass", assets.compassSprite,
                      Game::CollectibleKind::Compass, {2580.0f, 385.0f}, 4.1f);

    CreateCombatZone(entityManager, assets.gateSprite, 0, 1200.0f, 1700.0f, false);
    CreateCombatZone(entityManager, assets.gateSprite, 1, 1950.0f, 2450.0f, false);
    CreateCombatZone(entityManager, assets.gateSprite, 2, 2700.0f, 3250.0f, true);

    const auto portal = entityManager.CreateEntity("rift-portal");
    entityManager.AddComponent(portal, ECSEngine::LocationComponent{{3860.0f, 404.0f}});
    ECSEngine::SpriteComponent portalSprite{
        assets.portalFrames[0], {{0.0f, 0.0f}, 160.0f, 428.0f}, true};
    portalSprite.layer = 4;
    portalSprite.shaderID = assets.portalShader;
    portalSprite.tint = sf::Color(255, 255, 255, 90);
    entityManager.AddComponent(portal, portalSprite);
    ECSEngine::AnimationComponent portalAnimation;
    std::copy(assets.portalFrames.begin(), assets.portalFrames.end(),
              portalAnimation.frames.begin());
    portalAnimation.frameCount = assets.portalFrames.size();
    portalAnimation.ticksPerFrame = 5;
    portalAnimation.loop = true;
    portalAnimation.playing = false;
    entityManager.AddComponent(portal, portalAnimation);
    entityManager.AddComponent(portal, Game::PortalComponent{false});

    const auto session = entityManager.CreateEntity("game-session");
    entityManager.AddComponent(
        session, ECSEngine::SceneComponent{ECSEngine::SceneMode::Playing});
    const ECSEngine::Point2D cameraStart{764.0f, 640.0f};
    const auto camera = entityManager.CreateEntity("camera");
    entityManager.AddComponent(camera, ECSEngine::CameraComponent{
        cameraStart, 1.0f,
        {{102.4f, 0.0f}, 819.2f, 768.0f},
        {{307.2f, 0.0f}, 409.6f, 768.0f}, 0.08f});
    entityManager.AddComponent(camera, ECSEngine::CameraShake{0, {0.0f, 0.0f}});

    Game::GameSessionComponent sessionData{};
    sessionData.player = player;
    sessionData.powerSnack = snack;
    sessionData.portal = portal;
    sessionData.fallRespawnY = mapBottom;
    sessionData.camera = camera;
    sessionData.cameraStart = cameraStart;
    entityManager.AddComponent(session, sessionData);

    // Add all systems
    const auto showPause = [](ECSEngine::EngineView<COMPONENTS>* engineView) {
        engineView->AddScene(CreatePauseScene(*engineView));
    };

    sm.AddSystem(std::make_unique<Game::GameSceneSystem<COMPONENTS>>(showPause));
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::AnimationSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<Game::GameLogicSystem<COMPONENTS>>(assets, Game::GameBalance{}));
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<Game::OverlaySystem<COMPONENTS>>());

    return scene;
}

std::shared_ptr<ECSEngine::SceneView<COMPONENTS>> CreateStartMenuScene(
    ECSEngine::EngineView<COMPONENTS>& engine) {
    auto scene = engine.MakeScene();
    auto& entities = scene->GetEntityManager();
    const auto input = entities.CreateEntity("start-menu-input");
    entities.AddComponent(input, ECSEngine::InputComponent{input});

    const auto startGame = [](ECSEngine::EngineView<COMPONENTS>* engineView) {
        engineView->AddScene(CreateGameScene(*engineView));
    };
    scene->GetSystemManager().AddSystem(
        std::make_unique<Game::StartMenuSystem<COMPONENTS>>(startGame));
    return scene;
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && argv[1] == std::string("-path")) {
        gResourcePath = argv[2];
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path]\n";
    std::cout << "Using resource path: " << gResourcePath << "\n";

    if (!gResourcePath.empty() && gResourcePath.back() != '/') {
        gResourcePath += '/';
    }

    Engine engine(1024, 768, "The Upside Down");
    engine.AddScene(CreateStartMenuScene(engine));
    engine.Run();
    return 0;
}
