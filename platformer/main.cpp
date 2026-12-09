// Astro Run - CMPUT 350 Project 3.
// main() registers the shared assets, pushes the menu scene and runs the engine.
// The scene builders below create each scene's entities and systems.
#include <fstream>
#include <functional>
#include <iostream>
#include <string>
#include <unordered_map>

#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CollisionSystem.h"
#include "Game.h"
#include "GameSystems.h"
#include "GravitySystem.h"
#include "InputSystem.h"
#include "MovementSystem.h"
#include "ParticleSystem.h"
#include "ScoreSystem.h"
#include "SoundNames.h"
#include "SpriteSystem.h"

namespace Game {

Assets gAssets;
int gStartColumn = -1;  // -start <column>: begin the level at that map column (for testing/demos)

namespace {

const std::string kLevelFile = "level1.map";
const std::string kTiles = "spritesheet-tiles-default.png";
const std::string kCharacters = "spritesheet-characters-default.png";
const std::string kEnemies = "spritesheet-enemies-default.png";
const std::string kBackgrounds = "spritesheet-backgrounds-default.png";
const float kGravity = 1.1f;
const sf::Color kSky(150, 215, 245);

SpriteID Tile(EngineView& engine, const std::string& sheet, float x, float y, float size) {
    return engine.GetSpriteManager().RegisterTexture(gAssets.path + sheet, {{x, y}, size, size});
}

// Adds a sprite-only entity (no physics).
EntityID AddSprite(EntityManager& em, const std::string& name, Point2D at, SpriteID sprite,
                   Rect bounds, int layer, bool worldSpace = true, sf::Shader* shader = nullptr) {
    EntityID id = em.CreateEntity(name);
    em.AddComponent(id, ECSEngine::LocationComponent{at});
    SpriteComponent sc;
    sc.textureID = sprite;
    sc.bounds = bounds;
    sc.worldSpace = worldSpace;
    sc.layer = layer;
    sc.shader = shader;
    em.AddComponent(id, sc);
    return id;
}

// One line of menu text, centered horizontally at screen y (screen space).
EntityID AddText(EntityManager& em, TextLine line, float y, sf::Shader* shader = nullptr,
                 float scale = 1.0f) {
    float w = gAssets.textWidth[line] * scale;
    return AddSprite(em, "text", {(kWindowW - w) / 2.0f, y}, gAssets.text[line],
                     {{0.0f, 0.0f}, w, 96.0f * scale}, kLayerHud, false, shader);
}

// The three parallax hill layers, repeated across levelWidth. Each layer is placed so that its
// bottom is at the bottom of the window when the camera is at kCameraY.
void AddBackground(EntityManager& em, float levelWidth) {
    const float size = 512.0f;
    const float lift[3] = {150.0f, 70.0f, 0.0f};  // far hills sit higher on the screen
    for (int layer = 0; layer < 3; ++layer) {
        float p = kParallax[layer];
        float y = p * kCameraY + kWindowH / 2.0f - size - lift[layer];
        for (float x = -size; x < p * levelWidth + kWindowW + size; x += size - 1.0f)
            AddSprite(em, "hills", {x, y}, gAssets.hills[layer], {{0.0f, 0.0f}, size, size}, layer);
    }
}

// Adds the 3-digit number display used by the HUD (ScoreSystem updates it).
void AddNumber(EntityManager& em, Point2D at, float digitSize) {
    ECSEngine::ScoreComponent score{};
    for (int d = 0; d < 10; ++d) score.digitTextureID[d] = gAssets.digits[d];
    for (int i = 0; i < 3; ++i)
        score.digitID[i] = AddSprite(em, "digit", {at.x + i * digitSize * 0.7f, at.y}, gAssets.digits[0],
                                     {{0.0f, 0.0f}, digitSize, digitSize}, kLayerHud, false);
    EntityID id = em.CreateEntity("number");
    em.AddComponent(id, score);
}

// An entity whose only job is to receive keyboard input in a scene.
void AddKeyboard(EntityManager& em) {
    EntityID id = em.CreateEntity("keyboard");
    em.AddComponent(id, ECSEngine::InputComponent(id));
}

// Reads a map file (format from Project 2) and creates one entity per tile.
// dictionary 1 = decoration (Location + Sprite), dictionary 2 = solid (also a static Collision).
// Letters that are not in the dictionary are passed to onObject (the game objects).
void LoadMap(EngineView& engine, EntityManager& em, const std::string& file,
             const std::function<void(char, Point2D)>& onObject) {
    std::ifstream in(gAssets.path + file);
    if (!in) {
        std::cerr << "LoadMap: could not open " << gAssets.path + file << "\n";
        return;
    }
    struct TileType {
        SpriteID sprite;
        Rect box;
    };
    std::unordered_map<char, TileType> dictionary;
    std::string word;
    int dictType = 0;
    in >> word >> dictType;
    if (word != "dictionary" || (dictType != 1 && dictType != 2)) {
        std::cerr << "LoadMap: " << file << " does not start with 'dictionary 1|2'\n";
        return;
    }
    while (in >> word && word != "map") {
        std::string sheet;
        float sx, sy, sw, sh;
        in >> sheet >> sx >> sy >> sw >> sh;
        TileType tile{};
        tile.sprite = engine.GetSpriteManager().RegisterTexture(gAssets.path + sheet, {{sx, sy}, sw, sh});
        if (dictType == 2) {
            float bx, by, bw, bh;
            in >> bx >> by >> bw >> bh;
            tile.box = {{bx, by}, bw, bh};
        }
        dictionary[word[0]] = tile;
    }
    float originX, originY, tileW, tileH;
    int cols, rows;
    std::string originWord, tileWord, sizeWord, line;
    in >> originWord >> originX >> originY >> tileWord >> tileW >> tileH >> sizeWord >> cols >> rows;
    std::getline(in, line);

    for (int row = 0; row < rows && std::getline(in, line); ++row) {
        for (int col = 0; col < cols && col < static_cast<int>(line.size()); ++col) {
            char c = line[col];
            Point2D at(originX + col * tileW, originY + row * tileH);
            auto it = dictionary.find(c);
            if (it == dictionary.end()) {
                if (c != '.') onObject(c, at);
                continue;
            }
            bool liquid = (c == 'l' || c == 'L');  // lava ripples like water
            EntityID id = AddSprite(em, std::string(1, c), at, it->second.sprite,
                                    {{0.0f, 0.0f}, tileW, tileH}, kLayerTiles, true,
                                    liquid ? gAssets.water : nullptr);
            if (dictType == 2) {
                ECSEngine::CollisionComponent collision{};
                collision.staticEntity = 1;
                collision.doesDamage = (c == 'x' || liquid) ? 1 : 0;
                collision.collisionBox = it->second.box;
                collision.previousCollisionBox = Offset(it->second.box, at);
                em.AddComponent(id, collision);
            }
        }
    }
}

EntityID AddPlayer(EntityManager& em, Point2D start) {
    EntityID player = em.CreateEntity("player");
    em.AddComponent(player, ECSEngine::LocationComponent{start});
    em.AddComponent(player, ECSEngine::MovementComponent{{0.0f, 0.0f}});
    em.AddComponent(player, ECSEngine::GravityComponent(Point2D(0.0f, kGravity)));
    SpriteComponent sc;
    sc.bounds = {{0.0f, 0.0f}, 64.0f, 64.0f};
    sc.layer = kLayerPlayer;
    sc.SetAnimation(gAssets.playerIdle, 8);
    em.AddComponent(player, sc);
    ECSEngine::CollisionComponent collision{};
    collision.collisionBox = {{14.0f, 16.0f}, 36.0f, 48.0f};
    collision.previousCollisionBox = Offset(collision.collisionBox, start);
    em.AddComponent(player, collision);
    ECSEngine::InputComponent input(player);
    input.lastDash = ECSEngine::kDashInterval;
    em.AddComponent(player, input);
    em.AddComponent(player, ECSEngine::RespawnComponent{start});
    PlayerComponent state;
    state.lives = kStartLives;
    state.framesLeft = kTimeLimitSeconds * 60;
    em.AddComponent(player, state);
    return player;
}

void AddSlime(EntityManager& em, Point2D at) {
    EntityID id = em.CreateEntity("slime");
    em.AddComponent(id, ECSEngine::LocationComponent{at});
    em.AddComponent(id, ECSEngine::MovementComponent{{-1.5f, 0.0f}});
    em.AddComponent(id, ECSEngine::GravityComponent(Point2D(0.0f, kGravity)));
    SpriteComponent sc;
    sc.bounds = {{0.0f, 0.0f}, 64.0f, 64.0f};
    sc.layer = kLayerEnemies;
    sc.SetAnimation(gAssets.slimeWalk, 14);
    em.AddComponent(id, sc);
    ECSEngine::CollisionComponent collision{};
    collision.collisionBox = {{6.0f, 30.0f}, 52.0f, 34.0f};
    collision.previousCollisionBox = Offset(collision.collisionBox, at);
    em.AddComponent(id, collision);
    EnemyComponent enemy;
    enemy.kind = EnemyKind::kSlime;
    enemy.speed = 1.5f;
    enemy.minX = at.x - 160.0f;
    enemy.maxX = at.x + 160.0f;
    enemy.hitbox = {{8.0f, 32.0f}, 48.0f, 32.0f};
    em.AddComponent(id, enemy);
}

void AddBee(EntityManager& em, Point2D at, float phase) {
    EntityID id = AddSprite(em, "bee", at, gAssets.beeFly[0], {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerEnemies);
    em.GetComponent<SpriteComponent>(id).SetAnimation(gAssets.beeFly, 4);
    EnemyComponent enemy;
    enemy.kind = EnemyKind::kBee;
    enemy.speed = 0.03f;
    enemy.origin = at;
    enemy.phase = phase;
    enemy.hitbox = {{10.0f, 14.0f}, 44.0f, 38.0f};
    em.AddComponent(id, enemy);
}

// Creates the game object for a map letter that is not a tile.
void AddObject(EntityManager& em, char c, Point2D at, Point2D& playerStart, int& count) {
    ++count;
    switch (c) {
        case 'P':
            playerStart = at;
            break;
        case '*': {
            EntityID id = AddSprite(em, "gem", at, gAssets.gems[count % 3], {{8.0f, 8.0f}, 48.0f, 48.0f},
                                    kLayerPickups, true, gAssets.pulse);
            em.AddComponent(id, PickupComponent{PickupKind::kGem, {{12.0f, 12.0f}, 40.0f, 40.0f}});
            break;
        }
        case 'h': {
            EntityID id = AddSprite(em, "heart", at, gAssets.heart, {{8.0f, 8.0f}, 48.0f, 48.0f},
                                    kLayerPickups, true, gAssets.pulse);
            em.AddComponent(id, PickupComponent{PickupKind::kHeart, {{8.0f, 8.0f}, 48.0f, 48.0f}});
            break;
        }
        case 'k': {
            static int keyNumber = 0;
            EntityID id = AddSprite(em, "key", at, gAssets.keys[keyNumber++ % 3],
                                    {{4.0f, 4.0f}, 56.0f, 56.0f}, kLayerPickups, true, gAssets.pulse);
            em.AddComponent(id, PickupComponent{PickupKind::kKey, {{8.0f, 8.0f}, 48.0f, 48.0f}});
            break;
        }
        case 'e':
            AddSlime(em, at);
            break;
        case 'f':
            AddBee(em, at, count * 0.7f);
            break;
        case 'c': {
            EntityID id = AddSprite(em, "checkpoint", at, gAssets.flagDown[0],
                                    {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerDecor);
            em.AddComponent(id, CheckpointComponent{});
            break;
        }
        case 'F': {
            EntityID id = AddSprite(em, "goal", {at.x, at.y - 64.0f}, gAssets.goalFlag[0],
                                    {{0.0f, 0.0f}, 128.0f, 128.0f}, kLayerDecor, true, gAssets.pulse);
            em.GetComponent<SpriteComponent>(id).SetAnimation(gAssets.goalFlag, 12);
            em.AddComponent(id, GoalComponent{{{16.0f, 0.0f}, 96.0f, 128.0f}});
            break;
        }
        case 't': {
            EntityID id = AddSprite(em, "torch", at, gAssets.torch[0], {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerDecor);
            em.GetComponent<SpriteComponent>(id).SetAnimation(gAssets.torch, 10);
            break;
        }
        case 'v':
            AddSprite(em, "plant", at, gAssets.plant, {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerDecor);
            break;
        case 'X':
            AddSprite(em, "sign", at, gAssets.sign, {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerDecor);
            break;
        case 'w':
            AddSprite(em, "water", at, gAssets.waterTop, {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerWater, true,
                      gAssets.water);
            break;
        case 'W':
            AddSprite(em, "water", at, gAssets.waterBody, {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerWater, true,
                      gAssets.water);
            break;
        default:
            std::cerr << "Unknown map letter '" << c << "'\n";
    }
}

}  // namespace

void LoadAssets(EngineView& engine, const std::string& path) {
    gAssets.path = path;
    auto& sprites = engine.GetSpriteManager();
    for (int i = 0; i < kTextCount; ++i) {
        // widths printed by tools/make_text.py
        static const float kWidths[kTextCount] = {559, 475, 195, 327, 617, 662, 488,
                                                  540, 780, 854, 341, 117, 101, 650};
        gAssets.textWidth[i] = kWidths[i];
        gAssets.text[i] = sprites.RegisterTexture(path + "ui-text.png",
                                                  {{0.0f, 96.0f * i}, kWidths[i], 96.0f});
    }
    for (int d = 0; d <= 9; ++d) gAssets.digits[d] = Tile(engine, kTiles, 832.0f, 832.0f - 64.0f * d, 64.0f);

    // Background hills: black in this sheet means "nothing", so it is made transparent.
    const float hills[3][2] = {{512, 512}, {512, 256}, {768, 256}};
    for (int i = 0; i < 3; ++i)
        gAssets.hills[i] = sprites.RegisterTexture(path + kBackgrounds, {{hills[i][0], hills[i][1]}, 256, 256},
                                                   sf::Color::Black);
    gAssets.solid = sprites.RegisterTexture(path + kBackgrounds, {{8.0f, 264.0f}, 16.0f, 16.0f});

    gAssets.playerIdle = {Tile(engine, kCharacters, 0, 640, 128)};
    gAssets.playerWalk = {Tile(engine, kCharacters, 0, 256, 128), Tile(engine, kCharacters, 0, 384, 128)};
    gAssets.playerJump = {Tile(engine, kCharacters, 0, 128, 128)};
    gAssets.playerHurt = {Tile(engine, kCharacters, 0, 512, 128)};
    gAssets.slimeWalk = {Tile(engine, kEnemies, 128, 64, 64), Tile(engine, kEnemies, 128, 128, 64)};
    gAssets.beeFly = {Tile(engine, kEnemies, 448, 64, 64), Tile(engine, kEnemies, 448, 128, 64)};
    gAssets.gems = {Tile(engine, kTiles, 896, 128, 64), Tile(engine, kTiles, 896, 256, 64),
                    Tile(engine, kTiles, 896, 320, 64)};
    gAssets.keys = {Tile(engine, kTiles, 768, 0, 64), Tile(engine, kTiles, 768, 64, 64),
                    Tile(engine, kTiles, 768, 768, 64)};
    gAssets.heart = Tile(engine, kTiles, 832, 0, 64);
    gAssets.sparkle = Tile(engine, kTiles, 896, 192, 64);  // small diamond
    gAssets.dust = Tile(engine, kTiles, 960, 960, 64);     // small round shape
    gAssets.plant = Tile(engine, kTiles, 896, 0, 64);
    gAssets.sign = Tile(engine, kTiles, 640, 768, 64);
    gAssets.waterTop = Tile(engine, kTiles, 704, 640, 64);
    gAssets.waterBody = Tile(engine, kTiles, 704, 768, 64);
    gAssets.torch = {Tile(engine, kTiles, 0, 384, 64), Tile(engine, kTiles, 0, 448, 64)};
    gAssets.flagDown = {Tile(engine, kTiles, 896, 704, 64)};
    gAssets.flagUp = {Tile(engine, kTiles, 896, 384, 64), Tile(engine, kTiles, 896, 448, 64)};
    gAssets.goalFlag = {Tile(engine, kTiles, 896, 832, 64), Tile(engine, kTiles, 896, 896, 64)};

    auto& shaders = engine.GetShaderManager();
    shaders.RegisterShader(path + "shaders/pulse.frag", "pulse");
    shaders.RegisterShader(path + "shaders/water.frag", "water");
    shaders.RegisterShader(path + "shaders/flash.frag", "flash");
    gAssets.pulse = shaders.GetShader("pulse");
    gAssets.water = shaders.GetShader("water");
    gAssets.flash = shaders.GetShader("flash");

    auto& sounds = engine.GetSoundManager();
    sounds.RegisterSound(path + "sfx_jump.ogg", ECSEngine::kJumpSound);
    sounds.RegisterSound(path + "footstep_grass_003.ogg", ECSEngine::kLandSound);
    sounds.RegisterSound(path + "footstep_snow_001.ogg", ECSEngine::kWallSlideSound);
    sounds.RegisterSound(path + "sfx_jump-high.ogg", ECSEngine::kDashSound);
    sounds.RegisterSound(path + "sfx_gem.ogg", ECSEngine::kGemSound);
    sounds.RegisterSound(path + "error_008.ogg", ECSEngine::kHurtSound);
    sounds.RegisterSound(path + "laserLarge_000.ogg", ECSEngine::kStompSound);
}

ScenePtr MakeMenuScene(EngineView& engine) {
    ScenePtr scene = engine.MakeScene("menu");
    scene->SetClearColor(kSky);
    auto& em = scene->GetEntityManager();
    AddKeyboard(em);
    AddBackground(em, 40000.0f);
    // a running astronaut in the middle of the screen
    EntityID hero = AddSprite(em, "hero", {kWindowW / 2.0f - 64.0f, 440.0f}, gAssets.playerWalk[0],
                              {{0.0f, 0.0f}, 128.0f, 128.0f}, kLayerHud, false);
    em.GetComponent<SpriteComponent>(hero).SetAnimation(gAssets.playerWalk, 8);
    AddText(em, kTextTitle, 90.0f, gAssets.pulse, 1.3f);
    AddText(em, kTextGoal, 240.0f);
    AddText(em, kTextControls, 300.0f);
    AddText(em, kTextStart, 590.0f, gAssets.pulse);
    AddText(em, kTextQuit, 660.0f);

    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<MenuSystem>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>(kParallax));
    return scene;
}

ScenePtr MakeGameScene(EngineView& engine) {
    ScenePtr scene = engine.MakeScene("game");
    scene->SetClearColor(kSky);
    auto& em = scene->GetEntityManager();

    Point2D playerStart(192.0f, 576.0f);
    int objectCount = 0;
    float levelWidth = 0.0f;
    LoadMap(engine, em, kLevelFile, [&](char c, Point2D at) {
        AddObject(em, c, at, playerStart, objectCount);
        if (at.x + 64.0f > levelWidth) levelWidth = at.x + 64.0f;
    });
    AddBackground(em, levelWidth);
    if (gStartColumn >= 0) playerStart = Point2D(gStartColumn * 64.0f, 64.0f);
    EntityID player = AddPlayer(em, playerStart);

    // HUD (screen space): hearts, gem count, time left.
    for (int i = 0; i < kMaxLives; ++i) {
        EntityID heart = AddSprite(em, "life", {16.0f + i * 44.0f, 12.0f}, gAssets.heart,
                                   {{0.0f, 0.0f}, 44.0f, 44.0f}, kLayerHud, false);
        em.AddComponent(heart, HeartComponent{i});
    }
    for (int i = 0; i < kKeysNeeded; ++i) {
        EntityID key = AddSprite(em, "key icon", {16.0f + i * 44.0f, 60.0f}, gAssets.keys[i],
                                 {{0.0f, 0.0f}, 44.0f, 44.0f}, kLayerHud, false);
        em.AddComponent(key, HudComponent{HudComponent::kKeyIcon, i});
    }
    EntityID hint = AddText(em, kTextLocked, 120.0f);
    em.AddComponent(hint, HudComponent{HudComponent::kLockedHint, 0});
    AddSprite(em, "gem icon", {kWindowW / 2.0f - 90.0f, 10.0f}, gAssets.gems[0],
              {{0.0f, 0.0f}, 48.0f, 48.0f}, kLayerHud, false, gAssets.pulse);
    AddNumber(em, {kWindowW / 2.0f - 40.0f, 8.0f}, 52.0f);  // gems (first ScoreComponent)
    AddSprite(em, "time label", {kWindowW - 250.0f, 6.0f}, gAssets.text[kTextTime],
              {{0.0f, 0.0f}, gAssets.textWidth[kTextTime] * 0.6f, 96.0f * 0.6f}, kLayerHud, false);
    AddNumber(em, {kWindowW - 180.0f, 8.0f}, 52.0f);  // seconds (second ScoreComponent)

    // Camera: follows the player in x at a fixed height, stops at the level edges.
    EntityID camera = em.CreateEntity("camera");
    ECSEngine::CameraComponent cam{};
    cam.position = Point2D(kWindowW / 2.0f, kCameraY);
    cam.worldUnitsPerPixel = 1.0f;
    cam.hardExclusion = {{0.1f * kWindowW, 0.0f}, 0.8f * kWindowW, kWindowH};
    cam.softExclusion = {{0.3f * kWindowW, 0.0f}, 0.4f * kWindowW, kWindowH};
    cam.speed = 0.08f;
    cam.minX = kWindowW / 2.0f;
    cam.maxX = levelWidth - kWindowW / 2.0f;
    em.AddComponent(camera, cam);
    em.AddComponent(camera, ECSEngine::CameraFollower{player});
    em.AddComponent(camera, ECSEngine::CameraShake{0, {0.0f, 0.0f}});

    // Systems, in the order they run each frame.
    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<EnemySystem>());
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CollisionSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<GameRulesSystem>());
    sm.AddSystem(std::make_unique<ECSEngine::ParticleSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>(kParallax));
    return scene;
}

ScenePtr MakePauseScene(EngineView& engine) {
    ScenePtr scene = engine.MakeScene("pause");
    scene->SetSeeThrough(true);  // the frozen game is drawn under it
    auto& em = scene->GetEntityManager();
    AddKeyboard(em);
    EntityID shade = AddSprite(em, "shade", {0.0f, 0.0f}, gAssets.solid,
                               {{0.0f, 0.0f}, kWindowW, kWindowH}, kLayerFar, false);
    em.GetComponent<SpriteComponent>(shade).color = sf::Color(0, 0, 30, 150);
    AddText(em, kTextPaused, 250.0f, gAssets.pulse);
    AddText(em, kTextPauseHelp, 370.0f);
    AddText(em, kTextControls, 440.0f);

    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<PauseSystem>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return scene;
}

ScenePtr MakeEndScene(EngineView& engine, TextLine result, int gems, int secondsLeft) {
    ScenePtr scene = engine.MakeScene("end");
    scene->SetClearColor(result == kTextWin ? sf::Color(120, 200, 140) : sf::Color(60, 50, 90));
    auto& em = scene->GetEntityManager();
    AddKeyboard(em);
    AddText(em, result, 150.0f, gAssets.pulse, 1.2f);
    AddSprite(em, "gem icon", {kWindowW / 2.0f - 150.0f, 330.0f}, gAssets.gems[0],
              {{0.0f, 0.0f}, 64.0f, 64.0f}, kLayerHud, false, gAssets.pulse);
    AddNumber(em, {kWindowW / 2.0f - 60.0f, 330.0f}, 64.0f);
    AddSprite(em, "time label", {kWindowW / 2.0f - 190.0f, 418.0f}, gAssets.text[kTextTime],
              {{0.0f, 0.0f}, gAssets.textWidth[kTextTime], 96.0f}, kLayerHud, false);
    AddNumber(em, {kWindowW / 2.0f - 60.0f, 430.0f}, 64.0f);
    EntityID hero = AddSprite(em, "hero", {kWindowW / 2.0f - 48.0f, 540.0f},
                              result == kTextWin ? gAssets.playerJump[0] : gAssets.playerHurt[0],
                              {{0.0f, 0.0f}, 96.0f, 96.0f}, kLayerHud, false);
    (void)hero;
    AddText(em, kTextBackToMenu, 650.0f);

    // Fill in the two numbers (gems, seconds left); ScoreSystem draws them.
    auto& scores = em.GetComponentStorage<ECSEngine::ScoreComponent>();
    int n = 0;
    for (size_t i = 0; i < scores.mStorage.size(); ++i)
        if (scores.mValid[i]) scores.mStorage[i].score = (n++ == 0) ? gems : secondsLeft;

    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<EndSystem>());
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return scene;
}

}  // namespace Game

int main(int argc, char* argv[]) {
    std::string resourcePath = "../assets/";
    for (int i = 1; i + 1 < argc; i += 2) {
        if (argv[i] == std::string("-path")) resourcePath = argv[i + 1];
        if (argv[i] == std::string("-start")) Game::gStartColumn = std::stoi(argv[i + 1]);
    }
    std::cout << "Usage: " << argv[0] << " [-path resource_path] [-start map_column]\n";
    std::cout << "Using resource path: " << resourcePath << "\n";

    Game::Engine engine(static_cast<unsigned>(Game::kWindowW), static_cast<unsigned>(Game::kWindowH),
                        "Astro Run");
    Game::LoadAssets(engine, resourcePath);
    engine.AddScene(Game::MakeMenuScene(engine));
    engine.Run();
    return 0;
}
