// Vehicles: specs, arcade-realistic physics (bicycle model with tire grip, drift, damage),
// boats, a helicopter, and box-based visuals (with a first-person interior).
#pragma once
#include "../Engine/Core/Math.h"
#include "../Engine/Render/Renderer.h"
#include <vector>

namespace tw {

struct World;

enum class VehicleClass : uint8_t {
    Compact, Sedan, Sports, Muscle, SUV, Pickup, Van, Truck, Bus, Taxi, Police, Ambulance, Motorcycle, Boat, Helicopter,
    Convertible, Armored, Count
};
enum class VehicleKind : uint8_t { Car, Bike, Boat, Heli };

struct VehicleSpec {
    const char* name;
    VehicleKind kind;
    float length, width, height;
    float mass;       // kg (used for collision response)
    float accel;      // m/s^2 at low speed
    float maxSpeed;   // m/s
    float grip;       // lateral grip coefficient (1/s)
    float steerMax;   // radians
    float brake;      // m/s^2
    float wheelbase;
};
const VehicleSpec& vehicleSpec(VehicleClass c);

enum class Driver : uint8_t { None, Player, Traffic, Police, Emergency, Mission };

struct VehicleControls {
    float throttle = 0, brake = 0, steer = 0;  // steer: -1 left .. +1 right
    bool handbrake = false;
    float lift = 0;      // helicopter collective (-1..1)
    bool horn = false;
};

struct Vehicle {
    int id = 0;
    VehicleClass cls = VehicleClass::Sedan;
    Vec3 pos, vel;
    float yaw = 0, pitch = 0, roll = 0, yawRate = 0, steerAngle = 0;
    VehicleControls ctl;
    Vec3 color{0.6f, 0.6f, 0.6f}, color2{0.1f, 0.1f, 0.1f};
    float health = 1000;
    float dent[4] = {0, 0, 0, 0};  // front, rear, left, right deformation (0..1)
    bool destroyed = false, sinking = false;
    float burnTimer = 0, sinkTimer = 0;
    Driver driver = Driver::None;
    int driverPed = -1;
    bool lightsOn = false, sirenOn = false, engineOn = false;
    bool active = true;        // false = slot free
    bool persistent = false;   // mission / player-owned: never despawn
    bool parked = false;
    int engineLevel = 0;       // garage upgrade 0..3
    float rpm = 0;
    float rotor = 0;           // helicopter rotor angle / spin
    float hitCooldown = 0;
    float lastImpact = 0;
    // AI navigation
    int fromNode = -1, toNode = -1, nextNode = -1;
    float lane = 2.5f;
    float desiredSpeed = 12;
    float stuckTimer = 0, aiTimer = 0;
    int aiMode = 0;
    Vec3 aiTarget;
    bool braking = false;
    bool looted = false;  // armored truck already broken open

    const VehicleSpec& spec() const { return vehicleSpec(cls); }
    Vec3 forward() const { return forwardFromYaw(yaw); }
    Vec3 right() const { return rightFromYaw(yaw); }
    float speed() const { return length(vel); }
    float forwardSpeed() const { return dot(vel, forward()); }
};

void stepVehiclePhysics(Vehicle& v, World& w, float dt);
void resolveVehicleCollisions(World& w);  // vehicle-vehicle
void buildVehicleVisual(const Vehicle& v, std::vector<BoxInstance>& out, bool interiorView, float time);
// Circles approximating the footprint (for collisions and hit tests).
int vehicleCircles(const Vehicle& v, Vec3* centers, float& radius);
Vec3 randomCarColor(Rng& rng);

}  // namespace tw
