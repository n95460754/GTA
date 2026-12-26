// Photo-scanned CC0 prop models (Assets/Models, from Poly Haven). Order must match Tools/fetch_models.py.
#pragma once
#include "../Core/Math.h"

namespace tw {

enum MeshId : int {
    MESH_LAMP = 0, MESH_TRASHCAN, MESH_BENCH, MESH_HYDRANT, MESH_BARREL, MESH_TRASHBAG, MESH_PLANTER, MESH_FERN,
    MESH_CAFE_SET, MESH_SOFA, MESH_COFFEE_TABLE, MESH_COUNT
};

inline const char* meshFileName(int id) {
    static const char* n[MESH_COUNT] = {"street_lamp_01", "metal_trash_can", "modular_street_seating", "fire_hydrant", "barrel_03",
                                        "trashbag", "planter_box_01", "fern_02", "outdoor_table_chair_set_01", "sofa_02",
                                        "coffee_table_round_01"};
    return n[id];
}
// Native size in metres (x, y, z) of each model; used for collision and the legacy proxy boxes.
inline Vec3 meshNativeSize(int id) {
    static const Vec3 s[MESH_COUNT] = {{0.7f, 3.87f, 0.39f}, {1.78f, 0.91f, 0.56f}, {4.34f, 0.95f, 0.77f}, {0.87f, 0.8f, 0.32f},
                                       {0.63f, 0.93f, 0.64f}, {0.53f, 0.57f, 0.46f}, {0.91f, 0.42f, 0.41f}, {1.97f, 0.43f, 1.72f},
                                       {0.74f, 0.86f, 1.72f}, {1.81f, 0.71f, 0.82f}, {1.3f, 0.49f, 1.3f}};
    return s[id];
}

}  // namespace tw
