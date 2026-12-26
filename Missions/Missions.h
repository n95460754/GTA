// Data-driven mission system: story missions are lists of objectives; side activities
// (taxi fares, runway sprint) reuse the same objective runner.
#pragma once
#include "../Engine/Core/Math.h"
#include "../Vehicles/Vehicle.h"
#include "../World/City.h"
#include <string>
#include <vector>

namespace tw {

struct World;
class City;

enum class ObjType : uint8_t {
    Talk, GoTo, EnterVehicle, DriveTo, Checkpoints, LoseWanted, GetWanted, BoatTo,
    Rob, Follow, Destroy, Heist, CollectCash, Altitude, Skydive, Survive
};

struct Objective {
    ObjType type = ObjType::GoTo;
    std::string text;
    Vec3 pos;
    float radius = 6.f;
    float timeLimit = 0;  // 0 = none
    std::vector<Vec3> checkpoints;
    std::vector<std::string> lines;  // "NAME: line"
    bool spawnVehicle = false;
    VehicleClass vclass = VehicleClass::Sedan;
    Vec3 spawnPos;
    float spawnYaw = 0;
    int stars = 0;
    bool requireMissionVehicle = false;
    POIType poiType = POIType::GasStation;  // Rob
    float duration = 0;                     // Survive: seconds to hold out
    float targetSpeed = 13.f;               // Follow / Destroy / Heist: AI target cruise speed
};

struct MissionDef {
    std::string id, title, giver;
    Vec3 start;
    int reward = 0;
    int prereq = -1;   // index of mission that must be completed first
    bool nightOnly = false;
    bool repeatable = false;
    std::vector<Objective> objs;
};

class MissionSystem {
public:
    std::vector<MissionDef> defs;
    std::vector<bool> completed;
    int active = -1, step = 0;
    float timer = 0, stepTime = 0;
    int checkpoint = 0;
    int missionVehicle = -1;
    int targetVehicle = -1;    // vehicle to follow / destroy / rob
    float lostTimer = 0;
    int robPoi = -1;
    // Results of the last mission (shown on the results card).
    struct Result { std::string title; float time = 0, damage = 0; int maxStars = 0, reward = 0; int medal = 0; float timer = 0; } result;
    float startTime = 0, healthAtStart = 100, damageTaken = 0;
    int maxStars = 0;
    bool justPassed = false;
    Vec3 robPosCache, targetPosCache, cashPosCache;
    bool hasCash = false;
    int lineIndex = 0;
    float lineTimer = 0;
    std::string objectiveText;
    float bestSprint = 0;
    // Taxi side job
    bool taxiActive = false;
    int taxiStage = 0, taxiFares = 0, taxiPed = -1;
    Vec3 taxiPickup, taxiDrop;
    float taxiTimer = 0;

    void build(const City& city);
    void update(World& w, float dt, bool interactPressed, bool taxiTogglePressed);
    bool available(int i, const World& w) const;
    bool hasTarget(Vec3& out, float& radius) const;
    void fail(World& w, const std::string& reason);
    void abort(World& w);
    int storyCompleted() const;

private:
    void startMission(World& w, int i);
    void beginStep(World& w);
    void pass(World& w);
    void updateTaxi(World& w, float dt, bool toggle);
};

}  // namespace tw
