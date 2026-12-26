// Procedural state of "Coralina": the coastal city of Solmar Bay and its surroundings.
// Deterministic from a seed: the same seed always produces the same world (saves stay valid).
#pragma once
#include "../Engine/Core/Math.h"
#include "../Engine/Render/Renderer.h"
#include "../Physics/Collision.h"
#include <string>
#include <vector>

namespace tw {

enum class District : uint8_t {
    Ocean, Beach, OceanStrip, Downtown, Residential, Suburb, Port, Industrial, Airport, Swamp, Forest, Town, Island, Count
};
const char* districtName(District d);

enum class POIType : uint8_t {
    Motel, Penthouse, ClothingStore, Restaurant, Garage, GunShop, Hospital, PoliceStation, GasStation, Marina, Helipad,
    Nightclub, Diner, Count
};
const char* poiLabel(POIType t);  // short label used on the minimap

struct POI {
    POIType type;
    std::string name;
    Vec3 pos;        // interaction marker
    Vec3 spawnPos;   // where to place vehicles/people related to it
    float spawnYaw = 0;
    int cx = 0, cz = 0;
};

struct RoadNode {
    Vec3 pos;
    int nb[4] = {-1, -1, -1, -1};  // +X, -X, +Z, -Z
    bool signal = false;
    int degree() const { int d = 0; for (int n : nb) d += n >= 0; return d; }
};

struct ParkSpot { Vec3 pos; float yaw; District district; };
struct WaterRect { float x0, z0, x1, z1; };

struct Penthouse {
    Vec3 center;      // floor center (on tower roof)
    float floorY = 0;
    Vec3 bedPos, elevatorTop, elevatorBottom;
    float halfSize = 0;
};

class City {
public:
    static constexpr int G = 28;
    static constexpr float CELL = 100.f;
    static constexpr float ROAD_HALF = 10.f;
    static constexpr float WORLD = G * CELL;
    static constexpr float WATER_Y = -0.4f;
    static constexpr float ROAD_Y = 0.06f;
    static constexpr float LAND_Y = 0.16f;
    static constexpr float BRIDGE_Y = 0.6f;
    static constexpr int BRIDGE_ROW = 11;

    // detail: 0 = legacy/retro (fewer props) ... 3 = ultra
    void generate(uint32_t seed, int detail, StaticWorld& col, int threads = 4);

    District district(int cx, int cz) const;
    District districtAt(float x, float z) const;
    bool landCell(int cx, int cz) const;
    bool isWater(float x, float z, float* level = nullptr) const;
    bool onBridge(float x, float z) const;
    bool onRoad(float x, float z) const;
    float groundHeight(float x, float z) const;
    float coastX(float z) const;

    int nodeIndex(int i, int j) const { return j * (G + 1) + i; }
    bool segmentExists(int i, int j, int dir) const;  // dir 0 = +X, 2 = +Z from node (i,j)
    const POI* findPOI(POIType t) const;
    const POI* nearestPOI(POIType t, const Vec3& p) const;
    int randomRoadNodeNear(const Vec3& p, float minD, float maxD, Rng& rng) const;
    int nearestNode(const Vec3& p) const;

    std::vector<RoadNode> nodes;
    std::vector<BoxInstance> instances;
    std::vector<StaticChunk> chunks;
    std::vector<std::vector<MeshDraw>> cellMeshes;  // photo-scanned props per city cell (G*G)
    std::vector<POI> pois;
    std::vector<Vec3> lamps;            // light positions (top of lamp)
    std::vector<PointLight> neons;      // colored glow from signs
    std::vector<ParkSpot> parking;
    std::vector<WaterRect> ponds;
    std::vector<int> signalNodes;
    Penthouse penthouse;
    Vec3 playerStart;
    float playerStartYaw = 0;
    Vec3 heliSpawn, boatSpawn;
    float boatSpawnYaw = 0;
    uint32_t seed = 1;

private:
    std::vector<District> districts_;
    std::vector<uint8_t> segX_, segZ_;  // segment existence (+X / +Z from node)
    std::vector<uint8_t> bridgeX_;
    void classify();
    void buildRoads();
};

}  // namespace tw
