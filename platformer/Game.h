#pragma once

#include <array>
#include <memory>
#include <string>

#include "CameraComponent.h"
#include "CameraFollowerComponent.h"
#include "CameraShakeComponent.h"
#include "CollisionComponent.h"
#include "ECSEngine.h"
#include "GameComponents.h"
#include "GravityComponent.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "MovementComponent.h"
#include "ParticleComponent.h"
#include "RespawnComponent.h"
#include "ScoreComponent.h"
#include "SpriteComponent.h"

// Every scene uses the same list of component types.
#define COMPONENTS                                                                             \
    ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent, \
        ECSEngine::SpriteComponent, ECSEngine::CameraComponent, ECSEngine::CameraFollower,     \
        ECSEngine::InputComponent, ECSEngine::GravityComponent, ECSEngine::CameraShake,        \
        ECSEngine::ScoreComponent, ECSEngine::RespawnComponent, ECSEngine::ParticleComponent,  \
        Game::PlayerComponent, Game::EnemyComponent, Game::PickupComponent,                    \
        Game::CheckpointComponent, Game::GoalComponent, Game::HeartComponent,      \
        Game::HudComponent

namespace Game {

using Engine = ECSEngine::ECSEngine<COMPONENTS>;
using EngineView = ECSEngine::EngineView<COMPONENTS>;
using SceneView = ECSEngine::SceneView<COMPONENTS>;
using EntityManager = ECSEngine::EntityManager<COMPONENTS>;
using ScenePtr = std::shared_ptr<SceneView>;
using ECSEngine::SpriteComponent;

// Draw layers (low = behind). Layers 0..2 are the parallax background.
enum Layer {
    kLayerFar = 0,
    kLayerMid = 1,
    kLayerNear = 2,
    kLayerDecor = 3,
    kLayerTiles = 4,
    kLayerPickups = 5,
    kLayerEnemies = 6,
    kLayerPlayer = 7,
    kLayerWater = 8,
    kLayerParticles = 9,
    kLayerHud = 10,
};
// Parallax factor for layers 0, 1, 2 (all other layers move with the world).
const std::vector<float> kParallax = {0.2f, 0.4f, 0.65f};

// Lines of ui-text.png (see tools/make_text.py). Line i is at y = 96 * i.
enum TextLine {
    kTextTitle, kTextStart, kTextQuit, kTextPaused, kTextPauseHelp, kTextWin, kTextGameOver,
    kTextBackToMenu, kTextControls, kTextGoal, kTextTimeUp, kTextGems, kTextTime, kTextLocked,
    kTextCount
};

const float kLevelHeight = 896.0f;     // the level is 14 tiles tall
const float kCameraY = 480.0f;         // fixed camera height (world y at the window center)
const float kWindowW = 1024.0f;
const float kWindowH = 768.0f;
const int kTimeLimitSeconds = 480;     // 8 minutes to finish the level
const int kKeysNeeded = 3;            // keys needed to open the exit
const int kStartLives = 3;
const int kMaxLives = 5;

// Every sprite and shader the game uses. Registered once at startup (LoadAssets), then shared by
// all scenes. SpriteIDs and shader pointers stay valid for the whole life of the engine.
struct Assets {
    std::string path;  // folder with the asset files
    std::array<SpriteID, kTextCount> text{};
    std::array<float, kTextCount> textWidth{};
    std::array<SpriteID, 10> digits{};
    std::array<SpriteID, 3> hills{};  // far, mid, near background
    SpriteID solid = 0;               // plain square, tinted for overlays
    std::array<SpriteID, 1> playerIdle{};
    std::array<SpriteID, 2> playerWalk{};
    std::array<SpriteID, 1> playerJump{};
    std::array<SpriteID, 1> playerHurt{};
    std::array<SpriteID, 2> slimeWalk{};
    std::array<SpriteID, 2> beeFly{};
    std::array<SpriteID, 3> gems{};
    std::array<SpriteID, 3> keys{};
    SpriteID heart = 0, sparkle = 0, dust = 0, plant = 0, sign = 0, waterTop = 0, waterBody = 0;
    std::array<SpriteID, 2> torch{};
    std::array<SpriteID, 1> flagDown{};
    std::array<SpriteID, 2> flagUp{};
    std::array<SpriteID, 2> goalFlag{};
    sf::Shader* pulse = nullptr;  // glowing collectables
    sf::Shader* water = nullptr;  // water and lava ripples
    sf::Shader* flash = nullptr;  // player blinking after a hit
};
extern Assets gAssets;
extern int gStartColumn;

void LoadAssets(EngineView& engine, const std::string& path);

// Scene builders. Each returns a new scene filled with its entities and systems; the caller
// pushes it with EngineView::AddScene().
ScenePtr MakeMenuScene(EngineView& engine);
ScenePtr MakeGameScene(EngineView& engine);
ScenePtr MakePauseScene(EngineView& engine);
// result: kTextWin, kTextGameOver or kTextTimeUp
ScenePtr MakeEndScene(EngineView& engine, TextLine result, int gems, int secondsLeft);

}  // namespace Game
