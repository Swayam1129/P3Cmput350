#pragma once

#include <cmath>
#include <random>
#include <string>
#include <vector>

#include "Game.h"
#include "Keyboard.h"
#include "SoundNames.h"

// Systems that are specific to this game. Engine systems (movement, collision, sprites...)
// are in engine/. These hold the rules of the game and the scene changes.

namespace Game {

using ECSEngine::kContinue;
using ECSEngine::kExit;
using ECSEngine::tSystemReturn;
using System = ECSEngine::System<COMPONENTS>;

// ---------------------------------------------------------------------------------------------
// Small helpers

// true on the frame the key goes down, for any InputComponent in the scene.
inline bool KeyPressed(EntityManager& em, sf::Keyboard::Scancode key) {
    auto& inputs = em.GetComponentStorage<ECSEngine::InputComponent>();
    int k = static_cast<int>(key);
    for (size_t i = 0; i < inputs.mStorage.size(); ++i)
        if (inputs.mValid[i] && inputs.mStorage[i].keydown[k] && !inputs.mStorage[i].lastKeydown[k])
            return true;
    return false;
}

// Creates `count` particles flying out of `center` in random directions.
// Particles are created with AddComponent, so call this only when no component references
// are being held (it can resize the component storages).
inline void SpawnParticles(EntityManager& em, std::mt19937& random, Point2D center, int count,
                           SpriteID sprite, float size, float speed, float gravity, int life,
                           sf::Color color = sf::Color::White, float upward = 0.0f) {
    std::uniform_real_distribution<float> angle(0.0f, 6.2831853f);
    std::uniform_real_distribution<float> amount(0.4f, 1.0f);
    for (int i = 0; i < count; ++i) {
        float a = angle(random);
        float s = speed * amount(random);
        EntityID p = em.CreateEntity("particle");
        em.AddComponent(p, ECSEngine::LocationComponent{{center.x - size / 2.0f, center.y - size / 2.0f}});
        em.AddComponent(p, ECSEngine::MovementComponent{{std::cos(a) * s, std::sin(a) * s - upward}});
        if (gravity != 0.0f) em.AddComponent(p, ECSEngine::GravityComponent(Point2D(0.0f, gravity)));
        SpriteComponent sc;
        sc.textureID = sprite;
        sc.bounds = {{0.0f, 0.0f}, size, size};
        sc.layer = kLayerParticles;
        sc.color = color;
        em.AddComponent(p, sc);
        ECSEngine::ParticleComponent pc;
        pc.life = life;
        pc.fadeFrames = life / 2;
        pc.shrink = true;
        em.AddComponent(p, pc);
    }
}

// ---------------------------------------------------------------------------------------------
// Menu scene

// ENTER starts a new game (pushed on top of the menu). ESC ends the menu scene, which empties
// the stack and quits the game. The camera drifts right so the parallax background scrolls.
class MenuSystem : public System {
public:
    const std::string& GetName() const override {
        static std::string name = "MenuSystem";
        return name;
    }
    tSystemReturn Run(EngineView* engine, SceneView* scene) override {
        auto& em = scene->GetEntityManager();
        auto& wm = scene->GetWindowManager();
        mCameraX += 2.0f;
        wm.SetWorldCenter({mCameraX, kCameraY});
        if (KeyPressed(em, sf::Keyboard::Scancode::Enter)) engine->AddScene(MakeGameScene(*engine));
        if (KeyPressed(em, sf::Keyboard::Scancode::Escape)) return kExit;
        return kContinue;
    }

private:
    float mCameraX = kWindowW / 2.0f;
};

// ---------------------------------------------------------------------------------------------
// Pause scene

// ESC or P resumes (the pause scene ends). Q ends the pause scene AND the game scene under it,
// which goes back to the menu.
class PauseSystem : public System {
public:
    const std::string& GetName() const override {
        static std::string name = "PauseSystem";
        return name;
    }
    tSystemReturn Run(EngineView* engine, SceneView* scene) override {
        auto& em = scene->GetEntityManager();
        if (KeyPressed(em, sf::Keyboard::Scancode::Escape) || KeyPressed(em, sf::Keyboard::Scancode::P))
            return kExit;
        if (KeyPressed(em, sf::Keyboard::Scancode::Q)) {
            engine->PopScene();  // the game scene (this scene is popped by returning kExit)
            return kExit;
        }
        return kContinue;
    }
};

// ---------------------------------------------------------------------------------------------
// End scene (win / game over / time up)

// ENTER ends this scene, which shows the menu again (the game scene was already removed).
class EndSystem : public System {
public:
    const std::string& GetName() const override {
        static std::string name = "EndSystem";
        return name;
    }
    tSystemReturn Run(EngineView*, SceneView* scene) override {
        auto& em = scene->GetEntityManager();
        // short delay so a key held from the game does not skip the screen
        if (++mFrames > 30 && KeyPressed(em, sf::Keyboard::Scancode::Enter)) return kExit;
        return kContinue;
    }

private:
    int mFrames = 0;
};

// ---------------------------------------------------------------------------------------------
// Gameplay scene

// Moves enemies. Slimes walk at a constant speed and turn around at their patrol limits or when
// CollisionSystem bounced them off a wall (their x velocity changed sign). Bees fly a
// figure-8 around their start point. Sprites are flipped to face the way they move.
class EnemySystem : public System {
public:
    const std::string& GetName() const override {
        static std::string name = "EnemySystem";
        return name;
    }
    tSystemReturn Run(EngineView*, SceneView* scene) override {
        auto& em = scene->GetEntityManager();
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<EnemyComponent>(id)) continue;
            EnemyComponent& enemy = em.GetComponent<EnemyComponent>(id);
            Point2D& loc = em.GetComponent<ECSEngine::LocationComponent>(id).loc;
            SpriteComponent& sprite = em.GetComponent<SpriteComponent>(id);
            if (enemy.kind == EnemyKind::kSlime) {
                Point2D& v = em.GetComponent<ECSEngine::MovementComponent>(id).velocity;
                float dir = (v.x < 0) ? -1.0f : 1.0f;
                if (loc.x <= enemy.minX) dir = 1.0f;
                if (loc.x >= enemy.maxX) dir = -1.0f;
                v.x = dir * enemy.speed;
                sprite.flipX = dir > 0;  // the slime picture looks left
            } else {
                float oldX = loc.x;
                enemy.phase += enemy.speed;
                loc.x = enemy.origin.x + std::sin(enemy.phase) * 96.0f;
                loc.y = enemy.origin.y + std::sin(enemy.phase * 2.0f) * 32.0f;
                sprite.flipX = loc.x > oldX;  // the bee picture looks left
            }
        }
        return kContinue;
    }
};

// The rules of the game, run after collisions every frame:
//   - ESC opens the pause scene
//   - falling out of the level, spikes and lava (CollisionSystem) cost a life
//   - touching an enemy costs a life, unless the player lands on it from above (stomp)
//   - touching gems / hearts collects them; walking past a checkpoint moves the respawn point
//   - keys are collected like gems; the goal flag only works once all keys are found
//   - reaching the goal flag wins; running out of lives or time loses (the end scene replaces
//     this scene)
//   - picks the player's animation and updates the HUD (hearts, gem count, time)
// Particles are spawned at the end of Run(), after all component references are finished.
class GameRulesSystem : public System {
public:
    GameRulesSystem() : mRandom(std::random_device{}()) {}

    const std::string& GetName() const override {
        static std::string name = "GameRulesSystem";
        return name;
    }

    tSystemReturn Run(EngineView* engine, SceneView* scene) override {
        auto& em = scene->GetEntityManager();
        auto& sounds = engine->GetSoundManager();
        mBursts.clear();

        if (KeyPressed(em, sf::Keyboard::Scancode::Escape)) {
            engine->AddScene(MakePauseScene(*engine));
            return kContinue;
        }

        EntityID player = FindPlayer(em);
        if (!em.IsValid(player)) return kContinue;
        auto& state = em.GetComponent<PlayerComponent>(player);
        auto& loc = em.GetComponent<ECSEngine::LocationComponent>(player).loc;
        auto& v = em.GetComponent<ECSEngine::MovementComponent>(player).velocity;
        auto& col = em.GetComponent<ECSEngine::CollisionComponent>(player);
        auto& respawn = em.GetComponent<ECSEngine::RespawnComponent>(player);
        Rect body = Offset(col.collisionBox, loc);
        Point2D middle(body.topLeft.x + body.width / 2.0f, body.topLeft.y + body.height / 2.0f);

        if (state.framesLeft > 0) --state.framesLeft;
        if (state.invulnerable > 0) --state.invulnerable;

        // Fell out of the bottom of the level.
        if (loc.y > kLevelHeight) {
            mBursts.push_back({{middle.x, kLevelHeight - 40.0f}, gAssets.waterBody, 20, 14.0f, 7.0f,
                               0.3f, 40, sf::Color(120, 200, 255), 6.0f});
            loc = respawn.loc;
            v = Point2D(0.0f, 0.0f);
            ++respawn.deaths;
            sounds.GetSound(ECSEngine::kHurtSound).play();
        }
        // Deaths from spikes/lava (counted by CollisionSystem) or from falling.
        if (respawn.deaths > state.deathsSeen) {
            if (respawn.deaths == state.deathsSeen + 1 && loc.y <= kLevelHeight)
                mBursts.push_back({middle, gAssets.sparkle, 16, 16.0f, 6.0f, 0.2f, 35,
                                   sf::Color(255, 120, 80), 0.0f});
            state.lives -= respawn.deaths - state.deathsSeen;
            state.deathsSeen = respawn.deaths;
            state.invulnerable = 90;
        }

        // Landing dust.
        if (col.onGround && !state.wasOnGround && v.x != 0.0f)
            mBursts.push_back({{middle.x, body.topLeft.y + body.height}, gAssets.dust, 5, 14.0f,
                               2.0f, 0.0f, 20, sf::Color(230, 220, 200), 1.0f});
        state.wasOnGround = col.onGround;

        CheckPickups(engine, em, body, state);
        CheckEnemies(engine, em, body, state, v, respawn);
        CheckCheckpoints(engine, em, body, respawn);
        bool won = CheckGoal(em, body);
        if (won && state.keys < kKeysNeeded) {  // the exit is locked until all keys are found
            won = false;
            state.hintFrames = 120;
        }
        if (state.hintFrames > 0) --state.hintFrames;

        // Animation: hurt / jump / walk / idle, facing the way the player moves.
        auto& sprite = em.GetComponent<SpriteComponent>(player);
        if (state.invulnerable > 40)
            sprite.SetAnimation(gAssets.playerHurt, 8);
        else if (!col.onGround)
            sprite.SetAnimation(gAssets.playerJump, 8);
        else if (std::fabs(v.x) > 0.5f)
            sprite.SetAnimation(gAssets.playerWalk, 7);
        else
            sprite.SetAnimation(gAssets.playerIdle, 8);
        if (v.x < -0.1f) sprite.flipX = true;
        if (v.x > 0.1f) sprite.flipX = false;
        sprite.shader = state.invulnerable > 0 ? gAssets.flash : nullptr;

        int gems = state.gems, lives = state.lives, frames = state.framesLeft;
        UpdateHud(em, gems, lives, frames, state.keys, state.hintFrames);

        for (const Burst& b : mBursts)
            SpawnParticles(em, mRandom, b.center, b.count, b.sprite, b.size, b.speed, b.gravity,
                           b.life, b.color, b.upward);

        // Game over: the end scene replaces this scene (pops happen before pushes).
        int secondsLeft = frames / 60;
        if (won || lives <= 0 || frames <= 0) {
            TextLine result = won ? kTextWin : (lives <= 0 ? kTextGameOver : kTextTimeUp);
            engine->PopScene();
            engine->AddScene(MakeEndScene(*engine, result, gems, secondsLeft));
        }
        return kContinue;
    }

private:
    struct Burst {  // particles to create at the end of the frame
        Point2D center;
        SpriteID sprite;
        int count;
        float size, speed, gravity;
        int life;
        sf::Color color;
        float upward;
    };

    static EntityID FindPlayer(EntityManager& em) {
        for (const auto& e : em)
            if (em.IsValid(e.GetID()) && em.HasComponent<PlayerComponent>(e.GetID())) return e.GetID();
        return static_cast<EntityID>(-1);
    }

    void CheckPickups(EngineView* engine, EntityManager& em, const Rect& body, PlayerComponent& state) {
        mRemove.clear();
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<PickupComponent>(id)) continue;
            const auto& pickup = em.GetComponent<PickupComponent>(id);
            const Point2D& at = em.GetComponent<ECSEngine::LocationComponent>(id).loc;
            Rect box = Offset(pickup.box, at);
            if (!Overlaps(body, box)) continue;
            Point2D c(box.topLeft.x + box.width / 2.0f, box.topLeft.y + box.height / 2.0f);
            if (pickup.kind == PickupKind::kGem) {
                ++state.gems;
                mBursts.push_back({c, gAssets.sparkle, 8, 14.0f, 4.0f, 0.0f, 25,
                                   sf::Color(255, 255, 160), 0.0f});
            } else if (pickup.kind == PickupKind::kKey) {
                ++state.keys;
                mBursts.push_back({c, gAssets.sparkle, 18, 16.0f, 6.0f, 0.0f, 40,
                                   sf::Color(255, 230, 120), 2.0f});
            } else {
                if (state.lives < kMaxLives) ++state.lives;
                mBursts.push_back({c, gAssets.heart, 10, 18.0f, 4.0f, 0.0f, 30,
                                   sf::Color::White, 2.0f});
            }
            engine->GetSoundManager().GetSound(ECSEngine::kGemSound).play();
            mRemove.push_back(id);
        }
        for (EntityID id : mRemove) em.RemoveEntity(id);
    }

    void CheckEnemies(EngineView* engine, EntityManager& em, const Rect& body, PlayerComponent& state,
                      Point2D& v, ECSEngine::RespawnComponent& respawn) {
        mRemove.clear();
        float feet = body.topLeft.y + body.height;
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<EnemyComponent>(id)) continue;
            const auto& enemy = em.GetComponent<EnemyComponent>(id);
            Rect box = Offset(enemy.hitbox, em.GetComponent<ECSEngine::LocationComponent>(id).loc);
            if (!Overlaps(body, box)) continue;
            Point2D c(box.topLeft.x + box.width / 2.0f, box.topLeft.y + box.height / 2.0f);

            // Stomp: falling, and the feet were above the enemy's middle.
            if (v.y > 0.0f && feet - v.y <= box.topLeft.y + box.height / 2.0f) {
                v.y = -14.0f;
                mRemove.push_back(id);
                mBursts.push_back({c, gAssets.sparkle, 12, 16.0f, 5.0f, 0.3f, 30,
                                   sf::Color(200, 140, 255), 3.0f});
                engine->GetSoundManager().GetSound(ECSEngine::kStompSound).play();
            } else if (state.invulnerable == 0) {
                // Hurt: knocked back, loses a life (through the same counter as spikes).
                float away = (body.topLeft.x + body.width / 2.0f < c.x) ? -1.0f : 1.0f;
                v = Point2D(away * 10.0f, -12.0f);
                ++respawn.deaths;
                engine->GetSoundManager().GetSound(ECSEngine::kHurtSound).play();
            }
        }
        for (EntityID id : mRemove) em.RemoveEntity(id);
    }

    void CheckCheckpoints(EngineView* engine, EntityManager& em, const Rect& body,
                          ECSEngine::RespawnComponent& respawn) {
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<CheckpointComponent>(id)) continue;
            auto& cp = em.GetComponent<CheckpointComponent>(id);
            const Point2D& at = em.GetComponent<ECSEngine::LocationComponent>(id).loc;
            if (cp.reached || body.topLeft.x < at.x) continue;
            cp.reached = true;
            respawn.loc = Point2D(at.x, at.y - 8.0f);
            em.GetComponent<SpriteComponent>(id).SetAnimation(gAssets.flagUp, 12);
            mBursts.push_back({{at.x + 32.0f, at.y + 16.0f}, gAssets.sparkle, 14, 14.0f, 5.0f,
                               0.2f, 35, sf::Color(140, 220, 255), 2.0f});
            engine->GetSoundManager().GetSound(ECSEngine::kDashSound).play();
        }
    }

    static bool CheckGoal(EntityManager& em, const Rect& body) {
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<GoalComponent>(id)) continue;
            Rect box = Offset(em.GetComponent<GoalComponent>(id).box,
                              em.GetComponent<ECSEngine::LocationComponent>(id).loc);
            if (Overlaps(body, box)) return true;
        }
        return false;
    }

    // Gem count and seconds left go into the two ScoreComponents (ScoreSystem shows them);
    // hearts are hidden (alpha 0) when the player has fewer lives; key icons are dim until the
    // key is found; the "exit is locked" message shows while hintFrames > 0.
    static void UpdateHud(EntityManager& em, int gems, int lives, int framesLeft, int keys,
                          int hintFrames) {
        auto& scores = em.GetComponentStorage<ECSEngine::ScoreComponent>();
        int n = 0;
        for (size_t i = 0; i < scores.mStorage.size(); ++i) {
            if (!scores.mValid[i]) continue;
            scores.mStorage[i].score = (n == 0) ? gems : (framesLeft + 59) / 60;
            ++n;
        }
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<HeartComponent>(id)) continue;
            int index = em.GetComponent<HeartComponent>(id).index;
            em.GetComponent<SpriteComponent>(id).color.a = (index < lives) ? 255 : 0;
        }
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.IsValid(id) || !em.HasComponent<HudComponent>(id)) continue;
            const HudComponent& hud = em.GetComponent<HudComponent>(id);
            sf::Color& color = em.GetComponent<SpriteComponent>(id).color;
            if (hud.kind == HudComponent::kKeyIcon)
                color = (hud.index < keys) ? sf::Color::White : sf::Color(60, 60, 60, 120);
            else
                color.a = (hintFrames > 0) ? 255 : 0;
        }
    }

    std::mt19937 mRandom;
    std::vector<Burst> mBursts;    // reused every frame
    std::vector<EntityID> mRemove; // reused every frame
};

}  // namespace Game
