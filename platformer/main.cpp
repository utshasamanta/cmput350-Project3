#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <limits>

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
        Game::ParticleComponent, Game::GameSessionComponent
using Engine = ECSEngine::ECSEngine<COMPONENTS>;

struct TileDefinition {
    ECSEngine::SpriteID spriteID;
    ECSEngine::Rect spriteBounds;
    ECSEngine::Rect collisionBounds;
};

void LoadMap(Engine& engine, const std::string& path, const std::string& file) {
    std::ifstream input(path + file);

    if (!input) {
        throw std::runtime_error("Could not open map: " + path + file);
    }

    auto& sprites = engine.GetSpriteManager();
    auto& entities = engine.GetEntityManager();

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

        entry >> symbol >> textureFile >> sourceX >> sourceY >> sourceWidth >> sourceHeight;

        TileDefinition definition{};

        definition.spriteID = sprites.RegisterTexture(
            path + textureFile, {{sourceX, sourceY}, sourceWidth, sourceHeight});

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

    // Star image used by the S spawner.
    ECSEngine::SpriteID starSpriteID = 0;

    if (dictionaryType == 2) {
        starSpriteID = sprites.RegisterTexture(
            path + "spritesheet-tiles-default.png",
            {{640.0f, 320.0f}, 64.0f, 64.0f}
        );
    }

    // Read the grid.
    for (std::size_t row = 0; row < mapHeight; ++row) {
        std::getline(input, line);

        for (std::size_t column = 0; column < mapWidth; ++column) {
            const char symbol = column < line.size() ? line[column] : '.';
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

            ECSEngine::SpriteComponent tileSprite{tile.spriteID, tile.spriteBounds, true};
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

            if (dictionaryType == 2 && symbol == 'S') {
                ECSEngine::SpawnComponent spawner{};

                spawner.entityID = entity;
                spawner.spawnType = "star";
                spawner.spawnTextureID = starSpriteID;
                spawner.timeToNextSpawn = 120;
                spawner.timeBetweenSpawns = 120;
                spawner.totalSpawns = -1;  // Keep spawning throughout the game.

                entities.AddComponent(entity, spawner);
            }
        }
    }
}

Game::GameAssets RegisterGameAssets(Engine& engine) {
    auto& sprites = engine.GetSpriteManager();
    Game::GameAssets assets;
    const std::string characters = gResourcePath + "spritesheet-characters-default.png";
    const std::string enemies = gResourcePath + "spritesheet-enemies-default.png";
    const std::string tiles = gResourcePath + "spritesheet-tiles-default.png";

    assets.idleFrames[0] =
        sprites.RegisterTexture(characters, {{0.0f, 640.0f}, 128.0f, 128.0f});
    for (std::size_t frame = 0; frame < assets.runningFrames.size(); ++frame) {
        assets.runningFrames[frame] = sprites.RegisterTexture(
            characters, {{0.0f, static_cast<float>(frame) * 128.0f}, 128.0f, 128.0f});
    }
    for (std::size_t frame = 0; frame < assets.jumpingFrames.size(); ++frame) {
        assets.jumpingFrames[frame] = sprites.RegisterTexture(
            characters, {{0.0f, static_cast<float>(6 + frame) * 128.0f}, 128.0f, 128.0f});
    }
    for (std::size_t frame = 0; frame < assets.attackFrames.size(); ++frame) {
        assets.attackFrames[frame] = sprites.RegisterTexture(
            characters, {{0.0f, static_cast<float>(4 + frame) * 128.0f}, 128.0f, 128.0f});
    }
    for (std::size_t frame = 0; frame < assets.damageFrames.size(); ++frame) {
        assets.damageFrames[frame] = sprites.RegisterTexture(
            characters, {{0.0f, static_cast<float>(6 + frame) * 128.0f}, 128.0f, 128.0f});
    }

    for (std::size_t frame = 0; frame < assets.projectileFrames.size(); ++frame) {
        assets.projectileFrames[frame] = sprites.RegisterTexture(
            enemies, {{384.0f, static_cast<float>(frame) * 64.0f}, 64.0f, 64.0f});
    }
    assets.enemySprite = sprites.RegisterTexture(enemies, {{320.0f, 0.0f}, 64.0f, 64.0f});
    assets.bossSprite = sprites.RegisterTexture(enemies, {{384.0f, 0.0f}, 64.0f, 64.0f});
    assets.snackSprite = sprites.RegisterTexture(tiles, {{640.0f, 320.0f}, 64.0f, 64.0f});
    assets.portalSprite = assets.projectileFrames[0];
    assets.projectileShader = engine.GetShaderManager().RegisterFragmentShader(
        gResourcePath + "shaders/psychic_glow.frag");
    assets.portalShader = engine.GetShaderManager().RegisterFragmentShader(
        gResourcePath + "shaders/portal_distortion.frag", false);
    return assets;
}

ECSEngine::EntityID CreateGate(ECSEngine::EntityManager<COMPONENTS>& entities,
                               ECSEngine::SpriteID spriteID, float x) {
    const auto id = entities.CreateEntity("gate");
    entities.AddComponent(id, ECSEngine::LocationComponent{{x, 576.0f}});
    ECSEngine::SpriteComponent sprite{spriteID, {{0.0f, 0.0f}, 32.0f, 256.0f}, true};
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
    const auto leftGate = CreateGate(entities, gateSprite, startX - 50.0f);
    const auto rightGate = CreateGate(entities, gateSprite, endX + 30.0f);
    entities.AddComponent(zoneID, Game::CombatZoneComponent{
                                      startX, endX, leftGate, rightGate, zoneIndex,
                                      0, false, false, bossZone});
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
    Engine engine(1024, 768, "Rift Runner");

    engine.GetWindowManager().GetWindow()->setFramerateLimit(60);

    auto& sounds = engine.GetSoundManager();
    sounds.RegisterSound(gResourcePath + "sfx_jump.ogg", "jumpSmall");
    sounds.RegisterSound(gResourcePath + "sfx_jump-high.ogg", "jumpLong");
    sounds.RegisterSound(gResourcePath + "laserLarge_000.ogg", "dash");
    sounds.RegisterSound(gResourcePath + "footstep_grass_003.ogg", "land");
    sounds.RegisterSound(gResourcePath + "sfx_gem.ogg", "collect");
    sounds.RegisterSound(gResourcePath + "footstep_snow_001.ogg", "wall");

    // Load maps
    LoadMap(engine, gResourcePath, "sky.map");
    LoadMap(engine, gResourcePath, "world.map");
    const auto assets = RegisterGameAssets(engine);

    // Place player
    auto& entityManager = engine.GetEntityManager();
    auto player = entityManager.CreateEntity("player");
    entityManager.AddComponent(player, ECSEngine::LocationComponent{{700.0f, 640.0f}});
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
            700.0f + playerCollision.collisionBox.topLeft.x,
            640.0f + playerCollision.collisionBox.topLeft.y
        },
        playerCollision.collisionBox.width,
        playerCollision.collisionBox.height
    };

    entityManager.AddComponent(player, playerCollision);
    entityManager.AddComponent(player, ECSEngine::InputComponent{player});
    entityManager.AddComponent(player, ECSEngine::RespawnComponent{{700.0f, 640.0f}});
    entityManager.AddComponent(player, ECSEngine::CameraFollower{player});
    entityManager.AddComponent(player, Game::PlayerComponent{});
    ECSEngine::AnimationComponent playerAnimation;
    playerAnimation.frames[0] = assets.idleFrames[0];
    entityManager.AddComponent(player, playerAnimation);

    // Place one collectible outside the left wall for wall-jump testing.
    const auto starSprite = engine.GetSpriteManager().RegisterTexture(
        gResourcePath + "spritesheet-tiles-default.png", {{640.0f, 320.0f}, 64.0f, 64.0f});
    ECSEngine::CreateStar(entityManager, {512.0f, 256.0f}, {0.0f, 0.0f}, starSprite);

    const auto snack = entityManager.CreateEntity("power-core");
    entityManager.AddComponent(snack, ECSEngine::LocationComponent{{930.0f, 640.0f}});
    ECSEngine::SpriteComponent snackSprite{
        assets.snackSprite, {{0.0f, 0.0f}, 48.0f, 48.0f}, true};
    snackSprite.layer = 6;
    entityManager.AddComponent(snack, snackSprite);
    entityManager.AddComponent(snack, Game::CollectibleComponent{true});

    const auto gateSprite = engine.GetSpriteManager().RegisterTexture(
        gResourcePath + "spritesheet-tiles-default.png", {{192.0f, 192.0f}, 64.0f, 64.0f});
    CreateCombatZone(entityManager, gateSprite, 0, 1200.0f, 1700.0f, false);
    CreateCombatZone(entityManager, gateSprite, 1, 1950.0f, 2450.0f, false);
    CreateCombatZone(entityManager, gateSprite, 2, 2700.0f, 3250.0f, true);

    const auto portal = entityManager.CreateEntity("rift-portal");
    entityManager.AddComponent(portal, ECSEngine::LocationComponent{{3860.0f, 600.0f}});
    ECSEngine::SpriteComponent portalSprite{
        assets.portalSprite, {{0.0f, 0.0f}, 180.0f, 192.0f}, true};
    portalSprite.layer = 4;
    portalSprite.shaderID = assets.portalShader;
    portalSprite.tint = sf::Color(255, 255, 255, 90);
    entityManager.AddComponent(portal, portalSprite);
    entityManager.AddComponent(portal, Game::PortalComponent{false});

    const auto session = entityManager.CreateEntity("game-session");
    entityManager.AddComponent(session, ECSEngine::SceneComponent{});
    entityManager.AddComponent(session, Game::GameSessionComponent{player, snack, portal, 0, false});

    // The sheet stores 9 through 0 down column 13.
    ECSEngine::ScoreComponent score{};
    for (int digit = 0; digit < 10; ++digit) {
        score.digitTextureID[digit] = engine.GetSpriteManager().RegisterTexture(
            gResourcePath + "spritesheet-tiles-default.png",
            {{832.0f, static_cast<float>((13 - digit) * 64)}, 64.0f, 64.0f});
    }
    for (int digit = 0; digit < 3; ++digit) {
        const auto id = entityManager.CreateEntity("score-digit");
        score.digitID[digit] = id;
        entityManager.AddComponent(id, ECSEngine::LocationComponent{
                                           {844.0f + digit * 48.0f, 16.0f}});
        ECSEngine::SpriteComponent digitSprite{
            score.digitTextureID[0], {{0.0f, 0.0f}, 48.0f, 48.0f}, false};
        digitSprite.layer = 30;
        entityManager.AddComponent(id, digitSprite);
    }
    const auto scoreEntity = entityManager.CreateEntity("score");
    entityManager.AddComponent(scoreEntity, score);

    const auto camera = entityManager.CreateEntity("camera");
    entityManager.AddComponent(camera, ECSEngine::CameraComponent{
        {764.0f, 640.0f}, 1.0f,
        {{102.4f, 0.0f}, 819.2f, 768.0f},
        {{307.2f, 0.0f}, 409.6f, 768.0f}, 0.08f});
    entityManager.AddComponent(camera, ECSEngine::CameraShake{0, {0.0f, 0.0f}});

    // Add all systems
    auto& sm = engine.GetSystemManager();
    sm.AddSystem(std::make_unique<Game::SceneManagerSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::AnimationSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<Game::GameLogicSystem<COMPONENTS>>(assets, Game::GameBalance{}));
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpawnSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<Game::OverlaySystem<COMPONENTS>>());

    engine.Run();
    return 0;
}
