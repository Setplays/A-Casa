#ifndef LAN_H
#define LAN_H

#include "grapple.h"
#include <stddef.h>
#include <stdint.h>

#define LAN_PORT 27840
#define LAN_FRAME 16384
#define LAN_PLAYERS 4
#define LAN_REVIVE_SECONDS 3.0f
enum { LAN_OFF, LAN_HOST, LAN_GUEST };
enum { LAN_JUMP=1, LAN_FIRE=2, LAN_RELOAD=4, LAN_RESET=8, LAN_VOTE=16, LAN_AUTO_FIRE=32,
       LAN_REVIVE=64, LAN_DRAG=128 };

typedef struct {
    float yaw, pitch, forward, side;
    unsigned actions, interact, buy, equip;
} LanInput;

typedef struct {
    Grapple grab;
    int health, last_headshot;
    float feedback, hurt;
} LanPlayer;

typedef struct {
    Game game;
    LanPlayer player;
    int active, drag_owner, reviver;
    float revive_progress;
} LanMember;

typedef struct {
    uintptr_t socket;
    float send_clock, idle;
    unsigned char rx[LAN_FRAME], tx[LAN_FRAME];
    size_t used, sent, length;
    LanInput incoming;
} LanPeer;

typedef struct {
    uintptr_t listener;
    int role, connected, ready, connecting, slot, ai_target;
    float elapsed;
    LanPeer peers[LAN_PLAYERS];
    LanMember members[LAN_PLAYERS];
    LanInput outgoing;
    float aim_yaw, aim_pitch;
    char status[96];
} Lan;

int lan_start(Lan *lan, int role, const char *ip, unsigned short port);
void lan_close(Lan *lan);
int lan_valid_ipv4(const char *text);
size_t lan_local_ipv4(char (*addresses)[16],size_t capacity);
void lan_poll(Lan *lan, Game *game, World *world, Enemies *enemies, float dt);
int lan_rescue_target(const Lan *lan, const World *world, const Game *player);
int lan_grabbed_player(const Lan *lan, int attacker);
int lan_dragged_body(const Lan *lan, int rescuer);
void lan_host_step(Lan *lan, Game *host, World *world, Enemies *enemies,
                   const LanInput *input, float dt);
#endif
