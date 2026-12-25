#pragma once
#include "desi/math.hpp"
#include <array>

namespace desi {
struct Destination { const char* label; Vec3 position; };
inline constexpr std::array<Destination,8> destinations={{
    {"MUMBAI",{8,0.07f,8}},
    {"DESERT",{56*32.0f,0.07f,-14*32.0f}},
    {"FOREST",{88*32.0f,0.07f,-14*32.0f}},
    {"CYBER CITY",{120*32.0f,0.07f,-14*32.0f}},
    {"VILLAGE",{152*32.0f,0.07f,-14*32.0f}},
    {"BASE",{184*32.0f,0.07f,-14*32.0f}},
    {"COAST CITY",{220*32.0f+8,0.07f,-26*32.0f+8}},
    {"MIAMI",{14845.721f,0.07f,-8.053f}}
}};
struct TravelButton { float x,y,w,h; };
inline TravelButton travelButton(int i,int width,int height) {
    return {(0.04f+0.235f*(i%4))*width,(0.30f+0.25f*(i/4))*height,0.215f*width,0.18f*height};
}
inline int travelHit(float x,float y,int width,int height) {
    for(int i=0;i<static_cast<int>(destinations.size());++i) {
        auto b=travelButton(i,width,height);
        if(x>=b.x && x<=b.x+b.w && y>=b.y && y<=b.y+b.h) return i;
    }
    return -1;
}
inline TravelButton movementButton(int i,int width,int height) {
    return {(0.025f+0.105f*i)*width,0.035f*height,0.095f*width,0.09f*height};
}
inline int movementHit(float x,float y,int width,int height) {
    for(int i=0;i<4;++i) {
        auto b=movementButton(i,width,height);
        if(x>=b.x && x<=b.x+b.w && y>=b.y && y<=b.y+b.h) return i;
    }
    return -1;
}
}
