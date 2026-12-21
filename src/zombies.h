#ifndef ZOMBIES_H
#define ZOMBIES_H
#include "game.h"
#define MAX_ZOMBIES 32
#define MAX_LOOT 96
#define WAVE_BREAK 60.f
#define INFECTION_WARNING_SECONDS 2.f
#define VIRAL_RUN_SPEED 4.1f
#define MAX_DIRT 384
#define MAX_BLOOD 24
#define VIRAL_LEAP_TIME .57f
#define NAV_SIZE 149
#define NAV_CELLS (NAV_SIZE*NAV_SIZE)
#define NAV_STEP .5f
#define EMERGE_SECONDS 3.0f
#define FALL_SECONDS .65f
typedef enum { Z_UNUSED, Z_RISING, Z_WALKING, Z_FALLING, Z_CRAWLING, Z_STUNNED, Z_DEAD } ZombieState;
typedef enum { HIT_NONE, HIT_HEAD, HIT_BODY, HIT_LEG, HIT_OTHER_LEG } HitRegion;
typedef enum { COMMON, VIRAL, MUSCLE, SLIME, INFECTIOUS } ZombieKind;
typedef struct { float x,z; int cash,vaccine,ammo; float height; } Loot;
enum { ROUTE_PLAY, ROUTE_VOTE, ROUTE_FAILED };
typedef struct {
    unsigned collected, route_votes[2];
    int food, water, hunted, phase, deer_wave, deer_alive;
    float clock, deer_x, deer_z, deer_yaw;
    float traps[TRAP_COUNT];
} Campaign;
extern const float trap_sites[TRAP_COUNT][2];
extern const int trap_prices[TRAP_COUNT];
extern const char *const trap_names[TRAP_COUNT];
typedef struct {
    int enabled, number, pending, votes, players, entry;
    float rest;
} Wave;
typedef struct {
    float x,z,yaw,age,phase,attack_left,think_left,dir_x,dir_z,flash;
    float death_lean,death_y;
    float elevation, leap, leap_x, leap_z, climb_x, climb_z;
    int climbing, mounted;
    float grab_pose,bite_pose,knock_pose;
    int body_hits,crippled, legs, kind, damage, rescue_hits;
    int held, severed;
    float stun, tether_x,tether_y,tether_z;
    ZombieState state;
} Zombie;
typedef struct { float x,y,z,vx,vy,vz,life,size; } Dirt;
typedef struct { float x,y,z,age; } BloodImpact;
/* Mesmas pecas e transformacoes para desenho e raycast (sem caixas invisiveis maiores). */
typedef struct { float x,y,z,sx,sy,sz; HitRegion region; int skin; float angle; } ZombiePart;
typedef struct { float y,lean; } ZombiePose;
typedef enum { GRAB_NONE, GRAB_ENTER, GRAB_MASH, GRAB_PUNCH, GRAB_PUSH,
               GRAB_BITE, GRAB_FALL, GRAB_DEAD, GRAB_PULL } GrabState;
typedef struct {
    GrabState state;
    int owner,taps,key_held,attacker; /* attacker: slot do jogador + 1, ou zero */
    unsigned holders;
    int prone;
    float age,cooldown,pulse,blood;
    float start_yaw,start_pitch,target_yaw,target_pitch,away_x,away_z;
} Grapple;
typedef struct {
    Game *game;
    Grapple *grab;
    int *health;
    float *hurt;
} Combatant;
typedef struct {
    Grapple grab;
    Wave wave;
    Campaign campaign;
    Loot loot[MAX_LOOT];
    int has_infected;
    Zombie zombies[MAX_ZOMBIES]; Dirt dirt[MAX_DIRT]; int dirt_cursor;
    BloodImpact impacts[MAX_BLOOD]; unsigned impact_cursor;
    unsigned random_state;
    int spawning,kills,health,last_headshot;
    float spawn_left,nav_left,feedback,hurt;
    unsigned char blocked[NAV_CELLS],edges[NAV_CELLS];
    int distance[NAV_CELLS],queue[NAV_CELLS],nav_valid;
    float nav_doors[MAX_HOUSES];
} Enemies;
void wave_start(Enemies *e);
void wave_tick(Enemies *e,const World *world,Game *const players[],int slots,unsigned votes,float dt);
MapId campaign_vote(Enemies *e,const unsigned choices[],unsigned mask,float dt);
void campaign_update(Enemies *e,const World *w,Game *const alive[],int slots,float dt);
int campaign_buy_trap(Enemies *e,Game *g,const World *w,int trap);
int infection_warning(const Game *g);
float infection_warning_pose(const Game *g);
int infection_tick(Enemies *e,Game *g,Game *other,World *world,unsigned taps,float dt);
void loot_collect(Enemies *e,Game *g);
void blood_tick(Enemies *e,float dt);
float zombie_height(const Zombie *z);
float zombie_size(const Zombie *z);
void enemies_init(Enemies *e,unsigned seed);
void enemies_toggle(Enemies *e);
int enemies_alive(const Enemies *e);
int enemies_spawn_at(Enemies *e,const World *w,const Game *g,float x,float z);
void enemies_rebuild_nav(Enemies *e,const World *w,const Game *g);
void enemies_update_team(Enemies *e,const World *w,Combatant players[],int count,float dt);
HitRegion enemies_fire_team(Enemies *e,Game *g,const World *w,Combatant players[],int count);
void enemies_update(Enemies *e,const World *w,Game *g,float dt);
HitRegion enemies_fire(Enemies *e,Game *g,const World *w);
int zombie_damage(Enemies *e,int index,HitRegion region);
ZombiePose zombie_pose(const Zombie *z);
int zombie_parts(const Zombie *z,ZombiePart out[10]);
float zombie_ray(const Zombie *z,const float origin[3],const float direction[3],HitRegion *region);
float world_ray(const World *w,const float origin[3],const float direction[3],float maximum);
#endif
