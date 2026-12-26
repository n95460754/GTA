// Characters: the player and pedestrians (NPCs) share the same humanoid visual builder.
#pragma once
#include "../Engine/Core/Math.h"
#include "../Engine/Render/Renderer.h"
#include <vector>
#include <string>

namespace tw {

enum class PedType : uint8_t { Resident, Worker, Tourist, Jogger, Partygoer, Shopkeeper, Police, Medic, Story, Count };
enum class PedState : uint8_t { Walk, Idle, Chat, Flee, Cower, Phone, Dead, Knocked, InVehicle, Goto };

struct Outfit {
    Vec3 shirt{0.9f, 0.9f, 0.9f}, pants{0.2f, 0.25f, 0.35f}, skin{0.8f, 0.6f, 0.45f}, hair{0.1f, 0.08f, 0.06f};
    bool hat = false, sunglasses = false, jacket = false;
    Vec3 hatColor{0.9f, 0.9f, 0.9f};
};

struct Ped {
    int id = 0;
    bool active = true;
    Vec3 pos, vel;
    float yaw = 0;
    PedType type = PedType::Resident;
    PedState state = PedState::Walk;
    float health = 100;
    Outfit look;
    bool umbrella = false;
    float anim = 0, speed = 1.3f;
    // Sidewalk navigation: walk around block (bx,bz) corners; dir = +1/-1.
    int bx = 0, bz = 0, corner = 0, dir = 1;
    Vec3 target;
    float stateTimer = 0;
    int partner = -1;
    int line = -1;
    float lineTimer = 0;
    // Witness / reaction system
    float witnessTimer = 0, witnessHeat = 0;
    Vec3 crimePos, fearFrom;
    float fear = 0;
    float deadTimer = 0;
    bool persistent = false;
    int vehicle = -1;
    bool reportedBody = false;
    float shootCooldown = 0;
    bool alive() const { return state != PedState::Dead; }
};

// Builds the humanoid. pose: 0 standing/walking, 1 dead (lying), 2 swimming, 3 seated (driving),
// 4 cowering, 5 aiming a pistol, 6 skydiving.
void buildHumanoid(const Vec3& feet, float yaw, const Outfit& o, float anim, float moveAmount, int pose,
                   std::vector<BoxInstance>& out, bool umbrella = false, float scale = 1.f);
Outfit randomOutfit(PedType t, Rng& rng);
const char* pedChatLine(int idx);
int pedChatLineCount();
const char* pedShout(int idx);
int pedShoutCount();

}  // namespace tw
