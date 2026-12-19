#pragma once
#include <pthread.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <ctime>
#include <cerrno>

namespace tracecss {
inline constexpr std::uint64_t magic = 0x4353535452414345ull;
inline constexpr std::uint32_t protocol_version = 8;
inline constexpr int max_players = 128;
struct Vec3 {
    float x{}, y{}, z{};
    Vec3 operator+(Vec3 b) const { return {x+b.x,y+b.y,z+b.z}; }
    Vec3 operator-(Vec3 b) const { return {x-b.x,y-b.y,z-b.z}; }
    Vec3 operator*(float s) const { return {x*s,y*s,z*s}; }
    float length() const { return std::sqrt(x*x+y*y+z*z); }
    bool finite() const { return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z); }
};
struct Matrix { float m[4][4]{}; };
struct Config {
    bool active{true}, menu_open{false}, aim{false}, recoil{false}, bhop{false};
    bool recoil_return{true}, quick_stop{false}, silent_aim{false}, no_visual_recoil{false}, no_spread{false}, trigger{false};
    bool aim_key_down{false}, custom_aim_key{false}, visible_only{true}, ignore_team{true};
    float recoil_smoothing{40.f};
    float aim_fov{5.f}, smoothing{50.f}, recoil_percent{100.f}, max_distance_m{250.f};
    int aim_point{0};
};
struct Player {
    Vec3 origin{}, mins{}, maxs{}, aim_point{};
    std::int32_t index{}, health{}, team{};
    bool visible{};
    char name[64]{};
};
struct Snapshot {
    std::uint64_t timestamp_ns{}, frames{}, commands{};
    Matrix projection{};
    Vec3 eye{}, angles{};
    std::int32_t count{}, local_team{}, width{}, height{}, target_index{};
    bool in_game{};
    Player players[max_players]{};
};
enum class State : std::uint32_t { waiting, loading, ready, error, stopped };
struct Shared {
    std::uint64_t signature{};
    std::uint32_t version{}, bytes{}, game_pid{}, owner_uid{};
    pthread_mutex_t mutex{};
    std::uint64_t heartbeat_ns{};
    bool stop_requested{};
    State state{State::waiting};
    char status[256]{};
    Config config{};
    Snapshot snapshot{};
};
inline std::uint64_t now_ns() {
    timespec t{}; clock_gettime(CLOCK_MONOTONIC,&t);
    return std::uint64_t(t.tv_sec)*1000000000ull+t.tv_nsec;
}
 
inline bool try_lock(Shared* s) {
    int rc=pthread_mutex_trylock(&s->mutex);
    if(rc==EOWNERDEAD) return pthread_mutex_consistent(&s->mutex)==0;
    return rc==0;
}
inline float yaw_normalize(float v) { return std::remainder(v,360.f); }
inline Vec3 normalized_angles(Vec3 v) {
    return {std::clamp(v.x,-89.f,89.f),yaw_normalize(v.y),0.f};
}
inline Vec3 angle_to(Vec3 from,Vec3 to) {
    Vec3 d=to-from;
    constexpr float deg=57.29577951308232f;
    return normalized_angles({-std::atan2(d.z,std::hypot(d.x,d.y))*deg,std::atan2(d.y,d.x)*deg,0});
}
inline float angular_distance(Vec3 a,Vec3 b) {
    return std::hypot(yaw_normalize(a.x-b.x),yaw_normalize(a.y-b.y));
}
inline Vec3 smooth_angles(Vec3 current,Vec3 desired,float amount) {
    float divisor=1.f+std::clamp(amount,0.f,100.f)*.2f;
    return normalized_angles({current.x+yaw_normalize(desired.x-current.x)/divisor,
        current.y+yaw_normalize(desired.y-current.y)/divisor,0});
}
inline bool project(const Matrix& a,Vec3 p,float width,float height,float& x,float& y) {
    float w=a.m[3][0]*p.x+a.m[3][1]*p.y+a.m[3][2]*p.z+a.m[3][3];
    if(!std::isfinite(w)||w<.01f)return false;
    float cx=a.m[0][0]*p.x+a.m[0][1]*p.y+a.m[0][2]*p.z+a.m[0][3];
    float cy=a.m[1][0]*p.x+a.m[1][1]*p.y+a.m[1][2]*p.z+a.m[1][3];
    x=width*.5f*(1.f+cx/w);y=height*.5f*(1.f-cy/w);
    return std::isfinite(x)&&std::isfinite(y);
}
}
