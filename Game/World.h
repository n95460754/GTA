// The shared simulation state. Systems (Traffic, Pedestrians, Police, Missions...) are free
// functions over World so they can be unit-tested without a window or renderer.
#pragma once
#include "../Engine/Core/Math.h"
#include "../World/City.h"
#include "../World/Environment.h"
#include "../Physics/Collision.h"
#include "../Vehicles/Vehicle.h"
#include "../Characters/Character.h"
#include "../Missions/Missions.h"
#include "Settings.h"
#include <vector>
#include <string>
#include <deque>

namespace tw {

enum class LifeState : uint8_t { Alive, Dead, Busted };

struct Player {
    Vec3 pos, vel;
    float yaw = 0;
    float camYaw = 0, camPitch = -0.25f, camDist = 5.5f;
    bool firstPerson = false;
    bool onGround = true, swimming = false, sprinting = false, aiming = false;
    float health = 100, armor = 0, stamina = 1;
    int money = 750;
    int vehicle = -1;
    int ammo = 48;
    float fireCooldown = 0;
    float anim = 0, moveAmount = 0;
    Outfit outfit;
    LifeState life = LifeState::Alive;
    float lifeTimer = 0;
    float bustProgress = 0;
    bool inPenthouse = false;
    bool ownsPenthouse = false;
    int outfitIndex = 0;
    float lastCrimeTime = -100;
    float lastShotTime = -100;
    float underwaterTime = 0;
    bool freefall = false, parachute = false;
    float robProgress = 0;
    float airTime = 0;
    float speedometer = 0;
    float radioToastTimer = 0;
};

struct Wanted {
    float heat = 0;
    int stars = 0;
    Vec3 lastKnown;
    bool seenNow = false;
    float unseenTime = 0;
    float searchRadius = 0;
    float dispatchTimer = 0;
    float heliTimer = 0;
    float flash = 0;
    int heliVehicle = -1;
    float evadedToast = 0;
    float investigateTimer = 0;
    Vec3 investigatePos;
    bool investigating = false;
};

enum class SoundType : uint8_t { Gunshot, Crash, Explosion, Horn, Scream, Footstep, Splash, Cash, Beep, Thunder, Pickup, MissionPass, MissionFail, Door };
struct SoundEvent { SoundType type; Vec3 pos; float volume; };

struct Particle {
    Vec3 pos, vel;
    float life, maxLife, size;
    Vec3 color;
    bool emissive;
    float gravity;
};

struct Notification { std::string text; float timer; };
struct FeedPost { std::string handle, text; float timer; };
struct Pickup { Vec3 pos; int cash = 0; float life = 0; bool active = false; };
enum class AnimalType : uint8_t { Seagull, Pigeon, Alligator };
struct Animal {
    AnimalType type = AnimalType::Seagull;
    bool active = false;
    Vec3 pos, vel, home;
    float yaw = 0, anim = 0, phase = 0, radius = 20, height = 25, timer = 0, biteCooldown = 0;
    float health = 100;
    bool fleeing = false;
};

struct World {
    City city;
    StaticWorld col;
    Environment env;
    Settings settings;
    Player player;
    Wanted wanted;
    MissionSystem missions;
    std::vector<Vehicle> vehicles;
    std::vector<Ped> peds;
    std::vector<Particle> particles;
    std::vector<SoundEvent> sounds;
    std::deque<Notification> notes;
    std::deque<FeedPost> feed;
    std::vector<Pickup> pickups;
    std::vector<Animal> animals;
    std::vector<float> poiCooldown;
    int peakStarsPosted = 0;
    bool cinematic = false;
    std::string bigText, subtitle, helpText;
    float bigTextTimer = 0, subtitleTimer = 0, helpTimer = 0;
    Vec3 bigTextColor{1, 1, 1};
    Rng rng{0xC0FFEE};
    float time = 0;           // simulation seconds
    int nextId = 1;
    int radioStation = 1;     // 0 = off
    District lastDistrict = District::Count;
    float districtToast = 0;
    Vec3 camPos, camTarget;
    Vec3 camFwd{0, 0, 1};
    bool headless = false;    // no rendering (tests / self-test)

    // ---- helpers ----
    int spawnVehicle(VehicleClass c, const Vec3& pos, float yaw, Driver d);
    int spawnPed(PedType t, const Vec3& pos, float yaw);
    Vehicle* playerVehicle() { return player.vehicle >= 0 ? &vehicles[player.vehicle] : nullptr; }
    Vec3 playerPos() const { return player.vehicle >= 0 ? vehicles[player.vehicle].pos : player.pos; }
    void notify(const std::string& s, float t = 4.f);
    void big(const std::string& s, const Vec3& c, float t = 3.f) { bigText = s; bigTextColor = c; bigTextTimer = t; }
    void say(const std::string& s, float t = 4.f) { subtitle = s; subtitleTimer = t; }
    void help(const std::string& s, float t = 0.2f) { helpText = s; helpTimer = t; }
    void sound(SoundType t, const Vec3& p, float vol = 1.f) { sounds.push_back({t, p, vol}); }
    void emit(const Vec3& p, const Vec3& v, const Vec3& c, float life, float size, bool emissive, float gravity = 0);
    void explosion(const Vec3& p);
    void addMoney(int amount);
    void post(const std::string& handle, const std::string& text);
    void dropCash(const Vec3& p, int amount);
};

// Systems
void updateTraffic(World& w, float dt);
void updatePedestrians(World& w, float dt);
void updatePolice(World& w, float dt);
void updateWildlife(World& w, float dt);
void buildWildlifeVisuals(const World& w, std::vector<BoxInstance>& out);
void reportCrime(World& w, const Vec3& where, float heat, bool violent, const char* what);
void addHeatDirect(World& w, float heat);
void clearWanted(World& w);
int starsForHeat(float heat);
bool trafficSignalGreen(const World& w, int node, bool alongX);

}  // namespace tw
