#ifndef LAN_H
#define LAN_H

#include "grapple.h"
#include <stddef.h>
#include <stdint.h>

#define LAN_PORT 27840
#define LAN_FRAME 81920
#define LAN_PLAYERS PARTY_SIZE
#define TEAM_CAP (LAN_PLAYERS/2)
enum { SIDE_PENDING, SIDE_BLUE, SIDE_RED, SIDE_WATCH };
#define LAN_MOVE_HISTORY 64
#define LAN_TICK (1.0f/120)
#define LAN_REVIVE_SECONDS 3.0f
enum { LAN_OFF, LAN_HOST, LAN_GUEST };
enum { LAN_JUMP=1, LAN_FIRE=2, LAN_RELOAD=4, LAN_RESET=8, LAN_VOTE=16, LAN_AUTO_FIRE=32,
       LAN_REVIVE=64, LAN_DRAG=128, LAN_ROUTE_A=256, LAN_ROUTE_B=512, LAN_SPRINT=1024, LAN_ALT=2048, LAN_FISTS=4096, LAN_ALT_PRESS=8192, LAN_DUCK=16384 };

typedef struct {
    float yaw, pitch, forward, side;
    unsigned actions, interact, buy, equip, arrange, choose;
    uint32_t move_id;
} LanInput;

typedef struct {
    Grapple grab;
    int health, last_headshot;
    float feedback, hurt;
} LanPlayer;

typedef struct {
    Game game;
    LanPlayer player;
    int side,lane;
    float shield,respawn,change_delay;
    int active, drag_owner, reviver;
    float revive_progress;
} LanMember;

typedef struct {
    uintptr_t socket;
    float send_clock, idle;
    uint32_t probe,echo,damage,epoch,pending_damage,pending_epoch;
    double probe_time, ping_ms;
    unsigned held;
    float forward,side;
    int measuring;
    unsigned char rx[LAN_FRAME], tx[LAN_FRAME];
    size_t used, sent, length;
    LanInput incoming;
    uint32_t applied_move, applied_steps;
} LanPeer;

typedef struct { float x,y,z,yaw,phase,motion; } LanPose;

typedef struct {
    LanPose from,to;
    int kind;
} LanMotion;

typedef struct {
    uint32_t id,step;
    float yaw,forward,side;
    int jump,sprint,duck;
} LanMove;

typedef struct {
    Game game;
    LanMove history[LAN_MOVE_HISTORY], control;
    unsigned next,count;
    float time, offset_x, offset_y, offset_z;
    int running, jumped, jump_pending;
} LanPrediction;

typedef struct {
    int versus,score[2],winner;
    uintptr_t listener;
    int role, connected, ready, connecting, slot;
    float elapsed;
    unsigned ping[LAN_PLAYERS];
    unsigned char scratch[LAN_FRAME];
    LanPeer peers[LAN_PLAYERS];
    LanMember members[LAN_PLAYERS];
    LanInput outgoing;
    LanPrediction prediction;
    LanMotion member_motion[LAN_PLAYERS], zombie_motion[MAX_ZOMBIES];
    uint32_t match_epoch;
    float snapshot_age, snapshot_span;
    float aim_yaw, aim_pitch;
    char status[96];
} Lan;

#define VERSUS_LIMIT 15
int side_count(const Lan *l,int side);
int versus_live(const Lan *l);
int playing_slot(const Lan *l,int i);
void versus_start(Lan *l,Game *host,World *w,Enemies *e);
int lan_start(Lan *lan, int role, const char *ip, unsigned short port);
void lan_close(Lan *lan);
int lan_valid_ipv4(const char *text);
size_t lan_local_ipv4(char (*addresses)[16],size_t capacity);
void lan_poll(Lan *lan, Game *game, World *world, Enemies *enemies, float dt);
Game lan_view_game(const Lan *lan,const Game *game,const World *world);
LanPose lan_view_member(const Lan *lan,int slot);
void lan_view_zombies(const Lan *lan,Zombie output[],const Zombie input[]);
int lan_rescue_target(const Lan *lan, const World *world, const Game *player);
int lan_grabbed_player(const Lan *lan, int attacker);
int lan_dragged_body(const Lan *lan, int rescuer);
void lan_host_step(Lan *lan, Game *host, World *world, Enemies *enemies,
                   const LanInput *input, float dt);
#endif
