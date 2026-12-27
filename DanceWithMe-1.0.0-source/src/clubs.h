#pragma once
// Where the clubs are, from standing in each of them. Indoors only: the street outside doesn't count.
#include <cmath>
struct Club { const char* name; float x, y, z; };
constexpr Club CLUBS[] = {{"Jack of Hearts", -687, 1221, 3}, {"Nine1Nine", -685, 488, 4}, {"The Vault", -782, 471, 4}};
constexpr float AROUND = 35, UPDOWN = 15;
inline int clubAt(int interior, float x, float y, float z) {  // -1: none
    if (!interior) return -1;
    for (int i = 0; i < 3; i++) if (std::hypot(x - CLUBS[i].x, y - CLUBS[i].y) < AROUND && std::fabs(z - CLUBS[i].z) < UPDOWN) return i;
    return -1;
}
