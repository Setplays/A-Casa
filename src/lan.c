/* TCP local, com frames limitados e serializacao explicita independente do ABI. */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "lan.h"
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
typedef SOCKET Sock;
typedef int SockLength;
#define BAD INVALID_SOCKET
#define sock_close closesocket
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
typedef socklen_t SockLength;
#define BAD (-1)
#define sock_close close
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

typedef struct {
    unsigned char *data;
    size_t pos, end;
    int read, valid;
} Wire;

/* RTT medido no anfitriao, sem depender dos relogios dos convidados. */
static double milliseconds(void) {
#ifdef _WIN32
    LARGE_INTEGER now,hz;
    QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&now);
    return (double)now.QuadPart*1000/hz.QuadPart;
#else
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC,&now);
    return now.tv_sec*1000.0+now.tv_nsec/1e6;
#endif
}
static uint32_t word(Wire *w, uint32_t value) {
    if(w->pos+4>w->end) { w->valid=0; return 0; }
    unsigned char *p=w->data+w->pos;
    w->pos+=4;
    if(w->read) return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
    p[0]=(unsigned char)(value>>24); p[1]=(unsigned char)(value>>16);
    p[2]=(unsigned char)(value>>8); p[3]=(unsigned char)value;
    return value;
}

static unsigned short_word(Wire *w,unsigned value) {
    if(w->pos+2>w->end) { w->valid=0; return 0; }
    unsigned char *p=w->data+w->pos;
    w->pos+=2;
    if(w->read) return ((unsigned)p[0]<<8)|p[1];
    p[0]=(unsigned char)(value>>8); p[1]=(unsigned char)value;
    return value;
}

static void number(Wire *w,float *value) {
    uint32_t bits=0;
    _Static_assert(sizeof(float)==sizeof(uint32_t),"Protocolo requer float de 32 bits");
    if(!w->read) memcpy(&bits,value,4);
    bits=word(w,bits);
    if(w->read) {
        memcpy(value,&bits,4);
        if(!isfinite(*value)) { *value=0; w->valid=0; }
    }
}

enum { PACKED_SIGNATURE=0x41431304u, INPUT_SIGNATURE=0x41431301u, SNAPSHOT_SIGNATURE=0x41431302u, FULL_SIGNATURE=0x41431303u };

#define F(v) number(w,&(v))
#define I(v) do { uint32_t n=word(w,w->read?0:(uint32_t)(v)); if(w->read) (v)=n; } while(0)
static void wire_input(Wire *w,LanInput *i) {
    F(i->yaw); F(i->pitch); F(i->forward); F(i->side); I(i->move_id); I(i->actions); I(i->interact); I(i->buy); I(i->equip); I(i->arrange); I(i->choose);
}
static void wire_game(Wire *w,Game *g) {
    F(g->x); F(g->y); F(g->z); F(g->yaw); F(g->pitch); F(g->bob); F(g->motion); F(g->vy); I(g->grounded);
    F(g->flash_left); F(g->reload_left); F(g->chimney); F(g->kick_left);
    F(g->kick_forward); F(g->kick_side); F(g->kick_height); F(g->run_pose); I(g->fallen); I(g->sprint); I(g->running_jump);
    F(g->crouch); F(g->slide); F(g->slide_x); F(g->slide_z); F(g->slide_delay); I(g->duck_prev);
    I(g->fists); I(g->hybrid); I(g->combo); I(g->special); I(g->hooked);
    F(g->chain); F(g->punch); F(g->cooldown); F(g->ability);
    if(g->special==1) for(int j=0;j<10;j++) for(int k=0;k<3;k++) F(g->rope[j][k]);
    if(g->hybrid<0 || g->hybrid>H_SLIME || g->hooked<0 || g->hooked>BODY_COUNT ||
       g->special<0 || g->special>3 || (g->special && !g->hooked)) w->valid=0;
    I(g->magazine); I(g->reserve); I(g->reloading);
    for(int j=0;j<MAX_HOUSES;j++) I(g->ammo_taken[j]);
    I(g->weapon); I(g->owned); I(g->wallet);
    for(int j=0;j<WEAPONS;j++) {
        I(g->belt[j]);
        if(g->belt[j]<0 || g->belt[j]>WEAPONS) { w->valid=0; return; }
    }
    I(g->infected); I(g->frenzy); I(g->torn); I(g->episodes); I(g->taps); F(g->infection_clock); F(g->frenzy_age);
    if(g->weapon<0||g->weapon>=WEAPONS) w->valid=0;
}
static void wire_grab(Wire *w,Grapple *q) {
    I(q->state); I(q->owner); I(q->taps); I(q->holders); I(q->prone); I(q->attacker); F(q->age); F(q->pulse); F(q->blood);
}
static LanPlayer player_state(const Enemies *e) {
    return (LanPlayer){e->grab,e->health,e->last_headshot,e->feedback,e->hurt};
}

static void use_player(Enemies *e,LanPlayer p) {
    e->grab=p.grab; e->health=p.health; e->last_headshot=p.last_headshot;
    e->feedback=p.feedback; e->hurt=p.hurt;
}

static void wire_dirt(Wire *w,Enemies *e) {
    /* Particulas sao visuais. Envia somente as ativas mais recentes. */
    enum { DIRT_LIMIT=96 };
    int index[DIRT_LIMIT], count=0;
    if(!w->read) for(int i=0;i<MAX_DIRT && count<DIRT_LIMIT;i++) {
        int j=(e->dirt_cursor-1-i+MAX_DIRT)%MAX_DIRT;
        if(e->dirt[j].life>0) index[count++]=j;
    }
    I(count);
    if(count<0 || count>DIRT_LIMIT) { w->valid=0; return; }
    for(int i=0;i<count;i++) {
        Dirt *d=&e->dirt[w->read?i:index[i]];
        F(d->life); F(d->x); F(d->y); F(d->z); F(d->size);
    }
    if(w->read) for(int i=count;i<MAX_DIRT;i++) e->dirt[i].life=0;
}

static void wire_basis(Wire *w,float basis[3][3]) {
    for(int row=0;row<2;row++) for(int axis=0;axis<3;axis++) F(basis[row][axis]);
    if(w->read) for(int axis=0;axis<3;axis++) {
        int a=(axis+1)%3,b=(axis+2)%3;
        basis[2][axis]=basis[0][a]*basis[1][b]-basis[0][b]*basis[1][a];
    }
}

static void wire_snapshot(Wire *w,Lan *l,int slot,World *world,Enemies *e,
                          uint32_t *move_id,uint32_t *move_steps) {
    I(slot);
    if(slot<1 || slot>=LAN_PLAYERS) { w->valid=0; return; }
    if(w->read) l->slot=slot;
    uint32_t old_epoch=l->match_epoch;
    I(l->versus); I(l->score[0]); I(l->score[1]); I(l->winner);
    if(l->versus<0 || l->versus>1 || l->winner<0 || l->winner>2) { w->valid=0; return; }
    I(l->match_epoch); I(*move_id); I(*move_steps);
    for(int j=0;j<LAN_PLAYERS;j++) {
        LanMember *m=&l->members[j];
        I(m->active);
        if(!m->active) { if(w->read) l->ping[j]=0; }
        else {
            unsigned ping=short_word(w,l->ping[j]);
            if(w->read) l->ping[j]=ping;
        }
        if(m->active!=0 && m->active!=1) { w->valid=0; return; }
        if(!m->active) continue;
        I(m->side); F(m->shield); F(m->respawn); F(m->change_delay);
        if(m->side<0 || m->side>SIDE_WATCH) { w->valid=0; return; }
        wire_game(w,&m->game);
        m->game.slot=j;
        I(m->player.health); I(m->player.last_headshot);
        F(m->player.feedback); F(m->player.hurt);
        wire_grab(w,&m->player.grab);
        if(m->player.grab.attacker<0 || m->player.grab.attacker>LAN_PLAYERS) w->valid=0;
        I(m->drag_owner); I(m->reviver); F(m->revive_progress);
        if(m->drag_owner<0 || m->drag_owner>LAN_PLAYERS ||
           m->reviver<0 || m->reviver>LAN_PLAYERS) w->valid=0;
    }
    if(!l->members[0].active || !l->members[slot].active) w->valid=0;
    int map=world->map;
    I(map);
    if(map<MAP_HOME || map>=MAP_COUNT) { w->valid=0; return; }
    if(w->read && (map!=(int)world->map || old_epoch!=l->match_epoch || !l->ready))
        world_load(world,(MapId)map);
    F(world->clock);
    unsigned prior=world->damage_id;
    I(world->damage_id); I(world->doors); I(world->roofs);
    if(world->damage_id>MAX_BOXES+2*MAX_HOUSES) { w->valid=0; return; }
    /* TCP entrega em ordem. Repita o mapa de danos apenas quando mudar. */
    LanPeer *peer=&l->peers[slot];
    unsigned changed=world->damage_id && (peer->epoch!=l->match_epoch || peer->damage!=world->damage_id);
    I(changed);
    if(changed>1 || (w->read && !changed && prior!=world->damage_id && world->damage_id)) { w->valid=0; return; }
    if(changed) {
        for(int j=0;j<MAX_BOXES/32;j++) I(world->broken[j]);
        if(w->read) {
            for(int j=0;j<world->box_count;j++) if(world->broken[j/32]&(1u<<(j%32))) world->boxes[j].solid=0;
            for(int j=0;j<world->house_count;j++) if(world->doors&(1u<<j)) world->houses[j].open=2;
        }
        unsigned from=world->damage_id>BREAK_EVENTS?world->damage_id-BREAK_EVENTS:0;
        for(unsigned j=from;j<world->damage_id;j++) {
            BreakEvent *b=&world->events[j%BREAK_EVENTS];
            I(b->id); F(b->dx); F(b->dy); F(b->dz);
            if(b->id<0 || (b->id>=world->box_count && b->id<MAX_BOXES) ||
               b->id>=MAX_BOXES+2*MAX_HOUSES || (b->id>=MAX_BOXES && (b->id-MAX_BOXES)%MAX_HOUSES>=world->house_count)) {
                w->valid=0; return;
            }
            if(w->read && l->ready && j>=prior) world_shatter(world,b->id,b->dx,b->dy,b->dz);
        }
    }
    Campaign *c=&e->campaign;
    I(c->collected); I(c->food); I(c->water); I(c->hunted);
    I(c->phase); F(c->clock); I(c->route_votes[0]); I(c->route_votes[1]);
    I(c->deer_alive);
    if(c->deer_alive) { F(c->deer_x); F(c->deer_z); F(c->deer_yaw); }
    for(int j=0;j<TRAP_COUNT;j++) F(c->traps[j]);
    for(int j=0;j<world->house_count;j++) F(world->houses[j].door);
    I(e->spawning); I(e->kills);
    I(e->wave.enabled); I(e->wave.number); I(e->wave.pending); I(e->wave.votes);
    I(e->wave.players); I(e->wave.entry); F(e->wave.rest); F(e->wave.elapsed);
    for(int i=0;i<MAX_LOOT;i++) {
        Loot *drop=&e->loot[i];
        unsigned flags=(drop->cash?1u:0)|(drop->vaccine?2u:0)|(drop->ammo?4u:0);
        I(flags);
        if(flags&1) I(drop->cash); else drop->cash=0;
        drop->vaccine=(flags&2)!=0;
        if(flags&4) I(drop->ammo); else drop->ammo=0;
        if(flags) { F(drop->x); F(drop->z); F(drop->height); }
    }
    for(int j=0;j<BODY_COUNT;j++) {
        Zombie *z=&e->zombies[j];
        unsigned old_points=z->state==Z_UNUSED?0:zombie_rag_mask(z);
        float old_age=z->age;
        I(z->state);
        if(z->state==Z_UNUSED) continue;
        F(z->x); F(z->z); F(z->yaw); F(z->elevation); F(z->leap); I(z->climbing); I(z->mounted); F(z->age); F(z->phase); F(z->flash);
        F(z->death_lean); F(z->death_y); F(z->grab_pose); F(z->bite_pose); F(z->knock_pose);
        I(z->crippled); I(z->kind); I(z->legs); I(z->held); I(z->severed); F(z->stun);
        if(z->held==2) { F(z->tether_x); F(z->tether_y); F(z->tether_z); }
        if(z->kind<0||z->kind>INFECTIOUS || z->state<Z_RISING || z->state>Z_RAGDOLL) {
            w->valid=0; return;
        }
        I(z->burst_head); I(z->detached); I(z->ragdoll);
        I(z->wound_count);
        if(z->detached>ALL_ZOMBIE_PARTS || z->ragdoll<0 || z->ragdoll>2 || z->wound_count>MAX_WOUNDS) {
            w->valid=0; return;
        }
        for(unsigned k=0;k<z->wound_count;k++) {
            unsigned wound=short_word(w,w->read?0:z->wounds[k]);
            if(w->read) z->wounds[k]=wound;
            if((wound>>11)>=ZOMBIE_PARTS || ((wound>>2)&7)>=6 || !(wound&3u)) { w->valid=0; return; }
        }
        if(z->ragdoll) wire_basis(w,z->rag_frame);
        unsigned points=zombie_rag_mask(z);
        for(int k=0;k<RAGDOLL_PARTS;k++) if(points&(1u<<k)) {
            RagdollPoint *point=&z->rag_points[k];
            for(int axis=0;axis<3;axis++) {
                if(w->read) point->previous[axis]=point->pos[axis];
                F(point->pos[axis]); F(point->joint[axis]);
                if(w->read && (!(old_points&(1u<<k)) || z->age+.09f<old_age))
                    point->previous[axis]=point->pos[axis];
            }
            wire_basis(w,point->basis);
            F(point->sy);
            if(z->detached&(1u<<zombie_rag_piece(k))) F(point->spin);
            else if(w->read) point->spin=0;
            if(k==0) { I(point->face_up); F(point->bite); }
        }
    }
    wire_dirt(w,e);
    unsigned count=0;
    BloodImpact fresh[MAX_BLOOD];
    if(!w->read) {
        unsigned available=e->impact_cursor<MAX_BLOOD?e->impact_cursor:MAX_BLOOD;
        for(unsigned i=0;i<available;i++)
            if(e->impacts[i].age<1.65f) fresh[count++]=e->impacts[i];
    }
    I(count);
    if(count>MAX_BLOOD) { w->valid=0; return; }
    for(unsigned i=0;i<count;i++) {
        BloodImpact *p=w->read?&e->impacts[i]:&fresh[i];
        F(p->x); F(p->y); F(p->z); F(p->age); I(p->strength); I(p->id);
        if(p->strength>3) w->valid=0;
    }
    if(w->read) e->impact_cursor=count;
}
#undef F
#undef I

int lan_valid_ipv4(const char *text) {
    struct in_addr address;
    return text && inet_pton(AF_INET,text,&address)==1;
}

static void record_ipv4(char (*out)[16],size_t cap,size_t *used,const struct sockaddr_in *a) {
    unsigned first=ntohl(a->sin_addr.s_addr)>>24;
    if(first==0 || first==127 || *used>=cap) return;
    char ip[16];
    if(!inet_ntop(AF_INET,&a->sin_addr,ip,sizeof ip)) return;
    for(size_t i=0;i<*used;i++) if(strcmp(out[i],ip)==0) return;
    strcpy(out[(*used)++],ip);
}

size_t lan_local_ipv4(char (*out)[16],size_t cap) {
    size_t used=0;
#ifdef _WIN32
    ULONG bytes=15360;
    IP_ADAPTER_ADDRESSES *adapters=malloc(bytes);
    if(!adapters) return 0;
    ULONG result=GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|
        GAA_FLAG_SKIP_DNS_SERVER,NULL,adapters,&bytes);
    if(result==ERROR_BUFFER_OVERFLOW) {
        free(adapters);
        adapters=malloc(bytes);
        if(!adapters) return 0;
        result=GetAdaptersAddresses(AF_INET,GAA_FLAG_SKIP_ANYCAST|GAA_FLAG_SKIP_MULTICAST|
            GAA_FLAG_SKIP_DNS_SERVER,NULL,adapters,&bytes);
    }
    if(result==NO_ERROR) for(IP_ADAPTER_ADDRESSES *a=adapters;a;a=a->Next) {
        if(a->OperStatus!=IfOperStatusUp) continue;
        for(IP_ADAPTER_UNICAST_ADDRESS *u=a->FirstUnicastAddress;u;u=u->Next)
            if(u->Address.lpSockaddr && u->Address.lpSockaddr->sa_family==AF_INET)
                record_ipv4(out,cap,&used,(struct sockaddr_in *)u->Address.lpSockaddr);
    }
    free(adapters);
#else
    struct ifaddrs *interfaces=NULL;
    if(getifaddrs(&interfaces)==0) {
        for(struct ifaddrs *i=interfaces;i;i=i->ifa_next)
            if(i->ifa_addr && i->ifa_addr->sa_family==AF_INET)
                record_ipv4(out,cap,&used,(struct sockaddr_in *)i->ifa_addr);
        freeifaddrs(interfaces);
    }
#endif
    return used;
}

static int pending(void) {
#ifdef _WIN32
    int e=WSAGetLastError();
    return e==WSAEWOULDBLOCK||e==WSAEINPROGRESS||e==WSAEALREADY;
#else
    return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS||errno==EINTR;
#endif
}

static int nonblocking(Sock s) {
#ifdef _WIN32
    u_long enable=1;
    return ioctlsocket(s,FIONBIO,&enable)==0;
#else
    int flags=fcntl(s,F_GETFL);
    return flags>=0 && fcntl(s,F_SETFL,flags|O_NONBLOCK)==0;
#endif
}

static void clear_rescue(LanMember *m) {
    m->drag_owner=m->reviver=0;
    m->revive_progress=0;
}


static void init_member(LanMember *m,int slot) {
    *m=(LanMember){.player={.health=100,.grab={.owner=-1}}};
    game_init(&m->game);
    m->game.x=1.4f*(slot%4);
    m->game.z+=1.4f*(slot/4);
}
static void horde_spawn(Lan *l,const World *w,int slot) {
    Game *g=&l->members[slot].game;
    float z0=w->map==MAP_MANSION?10.5f:8.f;
    for(int k=0;k<144;k++) {
        int n=(slot+k)%144;
        float x=n<16?(n%4)*1.4f:((n-16)%16-8)*1.2f;
        float z=z0+(n<16?(n/4)*1.4f:((n-16)/16-3)*1.2f);
        if(world_player_blocked(w,x,EYE_HEIGHT,z,PLAYER_RADIUS+.08f)) continue;
        int taken=0;
        for(int j=0;j<LAN_PLAYERS;j++) if(slot!=j && l->members[j].active &&
            hypotf(l->members[j].game.x-x,l->members[j].game.z-z)<.88f) taken=1;
        if(!taken) { g->x=x; g->z=z; return; }
    }
}

static void close_peer(LanPeer *p) {
    if((Sock)p->socket!=BAD) sock_close((Sock)p->socket);
    memset(p,0,sizeof *p); p->socket=(uintptr_t)BAD;
}

static void drop_client(Lan *l,const char *status) {
    close_peer(&l->peers[0]);
    l->connected=l->ready=l->connecting=0;
    l->outgoing=(LanInput){0};
    l->prediction.running=0;
    memset(l->members,0,sizeof l->members);
    strcpy(l->status,status);
}

static void connected(LanPeer *p) {
    int on=1;
    setsockopt((Sock)p->socket,IPPROTO_TCP,TCP_NODELAY,(const char *)&on,sizeof on);
    p->idle=p->send_clock=0;
}

static void session_status(Lan *l) {
    int count=0;
    for(int i=0;i<LAN_PLAYERS;i++) count+=l->members[i].active;
    snprintf(l->status,sizeof l->status,"LAN: %d/%d jogadores | Voce: J%d",
             count,LAN_PLAYERS,l->slot+1);
}

int lan_start(Lan *l,int role,const char *ip,unsigned short port) {
    memset(l,0,sizeof *l); l->listener=(uintptr_t)BAD; l->aim_yaw=-90;
    for(int i=0;i<LAN_PLAYERS;i++) l->peers[i].socket=(uintptr_t)BAD;
#ifdef _WIN32
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data)!=0) return 0;
#endif
    l->role=role;
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET; addr.sin_port=htons(port);
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    Sock s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    l->peers[0].socket=(uintptr_t)s;
    if(s==BAD||!nonblocking(s)) goto fail;
    if(role==LAN_HOST) {
#ifndef _WIN32
        int reuse=1;
        setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
#endif
        if(bind(s,(struct sockaddr *)&addr,sizeof addr)!=0 || listen(s,LAN_PLAYERS)!=0) goto fail;
        l->listener=(uintptr_t)s; l->peers[0].socket=(uintptr_t)BAD;
        l->members[0].active=1;
        session_status(l);
    } else {
        if(!ip||inet_pton(AF_INET,ip,&addr.sin_addr)!=1) goto fail;
        if(connect(s,(struct sockaddr *)&addr,sizeof addr)==0) {
            connected(&l->peers[0]); l->connected=1;
            strcpy(l->status,"LAN: sincronizando...");
        } else if(pending()) {
            l->connecting=1; strcpy(l->status,"LAN: conectando...");
        } else goto fail;
    }
    return 1;
fail:
    lan_close(l);
    return 0;
}

void lan_close(Lan *l) {
    if(!l->role) return;
    drop_client(l,"LAN encerrada");
    for(int i=1;i<LAN_PLAYERS;i++) close_peer(&l->peers[i]);
    if((Sock)l->listener!=BAD) sock_close((Sock)l->listener);
    l->listener=(uintptr_t)BAD;
#ifdef _WIN32
    WSACleanup();
#endif
    l->versus=0; l->role=LAN_OFF;
}

static void drop_guest(Lan *l,Enemies *e,int slot) {
    LanMember *m=&l->members[slot];
    if(m->active) grapple_release(e,&m->player.grab);
    close_peer(&l->peers[slot]);
    e->zombies[MAX_ZOMBIES+slot]=(Zombie){0};
    m->active=0; l->ping[slot]=0; clear_rescue(m);
    e->wave.votes&=~(1u<<slot);
    e->campaign.route_votes[0]&=~(1u<<slot);
    e->campaign.route_votes[1]&=~(1u<<slot);
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *body=&l->members[i];
        if(body->drag_owner==slot+1 || body->reviver==slot+1) clear_rescue(body);
        if(body->player.grab.attacker==slot+1) grapple_cancel_player(&body->player.grab);
    }
}

static void accept_guests(Lan *l) {
    for(int n=0;n<LAN_PLAYERS;n++) {
        Sock s=accept((Sock)l->listener,NULL,NULL);
        if(s==BAD) return;
        if(!nonblocking(s)) { sock_close(s); continue; }
        int slot=1;
        while(slot<LAN_PLAYERS && (Sock)l->peers[slot].socket!=BAD) slot++;
        if(slot==LAN_PLAYERS) {
            unsigned char packet[8];
            Wire w={packet,0,sizeof packet,0,1};
            word(&w,sizeof packet); word(&w,FULL_SIGNATURE);
            send(s,(const char *)packet,sizeof packet,MSG_NOSIGNAL);
            sock_close(s);
            continue;
        }
        init_member(&l->members[slot],slot);
        l->peers[slot].socket=(uintptr_t)s;
        l->peers[slot].incoming.yaw=-90;
        connected(&l->peers[slot]);
    }
}

static void apply_input(LanInput *dest,LanInput i) {
    dest->move_id=i.move_id;
    dest->yaw=fmodf(i.yaw,360); dest->pitch=fmaxf(-85,fminf(85,i.pitch));
    dest->forward=fmaxf(-1,fminf(1,i.forward)); dest->side=fmaxf(-1,fminf(1,i.side));
    dest->actions&=~(LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT);
    dest->actions|=i.actions&(LAN_ALT_PRESS|LAN_FISTS|LAN_JUMP|LAN_FIRE|LAN_RELOAD|LAN_VOTE|LAN_DRAG|LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT);
    unsigned route=i.actions&(LAN_ROUTE_A|LAN_ROUTE_B);
    if(route) dest->actions=(dest->actions&~(LAN_ROUTE_A|LAN_ROUTE_B))|route;
    if(i.buy && i.buy<=2*WEAPONS+TRAP_COUNT) dest->buy=i.buy;
    if(i.choose>=SIDE_BLUE && i.choose<=SIDE_WATCH) dest->choose=i.choose;
    if(i.arrange && i.arrange<=WEAPONS*(WEAPONS+1)) dest->arrange=i.arrange;
    if(i.equip && i.equip<=WEAPONS) dest->equip=i.equip;
    dest->interact+=i.interact>QTE_MAX_TAPS?QTE_MAX_TAPS:i.interact;
    if(dest->interact>QTE_MAX_TAPS) dest->interact=QTE_MAX_TAPS;
}

static LanPose game_pose(const Game *g) {
    return (LanPose){g->x,g->y,g->z,g->yaw,g->bob,g->motion};
}

static LanPose blend_pose(LanMotion m,float t) {
    float angle=remainderf(m.to.yaw-m.from.yaw,360);
    return (LanPose){m.from.x+(m.to.x-m.from.x)*t, m.from.y+(m.to.y-m.from.y)*t,
                     m.from.z+(m.to.z-m.from.z)*t, m.from.yaw+angle*t,
                     m.from.phase+(m.to.phase-m.from.phase)*t, m.from.motion+(m.to.motion-m.from.motion)*t};
}

static float snapshot_fraction(const Lan *l) {
    return l->snapshot_span>0?fminf(1,l->snapshot_age/l->snapshot_span):1;
}

static void set_motion(LanMotion *m,LanPose target,int kind,float progress,int reset) {
    LanPose current=blend_pose(*m,progress);
    if(reset || kind!=m->kind || hypotf(current.x-target.x,current.z-target.z)>2.0f)
        current=target;
    *m=(LanMotion){current,target,kind};
}

static void refresh_motion(Lan *l,const Enemies *e,int reset) {
    float progress=snapshot_fraction(l);
    for(int i=0;i<LAN_PLAYERS;i++) {
        const LanMember *m=&l->members[i];
        int kind=m->active?(m->player.health>0?1:2):0;
        set_motion(&l->member_motion[i],game_pose(&m->game),kind,progress,reset);
    }
    for(int i=0;i<MAX_ZOMBIES;i++) {
        const Zombie *z=&e->zombies[i];
        set_motion(&l->zombie_motion[i],(LanPose){.x=z->x,.y=zombie_height(z),.z=z->z,.yaw=z->yaw,.phase=z->phase},z->state,progress,reset);
    }
    if(reset) l->snapshot_span=.026f;
    else if(l->snapshot_age>.012f) {
        float interval=fminf(.10f,fmaxf(1.0f/30,l->snapshot_age));
        l->snapshot_span+=.30f*(.78f*interval-l->snapshot_span);
    }
    l->snapshot_age=0;
}

LanPose lan_view_member(const Lan *l,int slot) {
    if(l->role!=LAN_GUEST) return game_pose(&l->members[slot].game);
    return blend_pose(l->member_motion[slot],snapshot_fraction(l));
}

void lan_view_zombies(const Lan *l,Zombie output[],const Zombie input[]) {
    float progress=snapshot_fraction(l);
    for(int i=0;i<MAX_ZOMBIES;i++) {
        output[i]=input[i];
        if(l->role!=LAN_GUEST || !l->ready) continue;
        LanPose pose=blend_pose(l->zombie_motion[i],progress);
        output[i].x=pose.x; output[i].z=pose.z; output[i].yaw=pose.yaw; output[i].phase=pose.phase;
        output[i].elevation+=pose.y-zombie_height(&output[i]);
        unsigned points=zombie_rag_mask(&input[i]);
        for(int k=0;k<RAGDOLL_PARTS;k++) if(points&(1u<<k)) {
            RagdollPoint *p=&output[i].rag_points[k];
            for(int axis=0;axis<3;axis++) p->pos[axis]=p->previous[axis]+(p->pos[axis]-p->previous[axis])*progress;
        }
    }
}

static int can_predict(const Lan *l,const Game *g,const Enemies *e) {
    return !(l->versus && (l->winner || !playing_slot(l,l->slot) || !versus_live(l))) && !g->fallen && g->special<2 && l->ready && e->health>0 && e->campaign.phase==ROUTE_PLAY && !grapple_busy(e) && !g->frenzy &&
           !infection_warning(g) && !l->members[l->slot].drag_owner;
}

static void simulate_move(Game *g,const World *w,LanMove m) {
    g->yaw=m.yaw; g->sprint=m.sprint; g->duck=m.duck;
    game_move(g,w,LAN_TICK,m.forward,m.side,m.jump);
}

static void predict_motion(Lan *l,const Game *g,const World *w,const Enemies *e,float dt) {
    LanPrediction *p=&l->prediction;
    int allowed=can_predict(l,g,e);
    if(!allowed) {
        p->running=0; p->count=0; p->time=0; p->jump_pending=0;
        return;
    }
    int dragging=lan_dragged_body(l,l->slot)>=0;
    float forward=l->outgoing.forward, side=l->outgoing.side;
    if(dragging) {
        float scale=.5f/fmaxf(1,hypotf(forward,side));
        forward*=scale; side*=scale;
    }
    int duck=!dragging && (l->outgoing.actions&LAN_DUCK);
    int sprint=!dragging && (l->outgoing.actions&LAN_SPRINT);
    int jump=!dragging && !p->jumped && (l->outgoing.actions&LAN_JUMP);
    float yaw=l->outgoing.yaw;
    if(!p->running || duck!=p->control.duck || sprint!=p->control.sprint || forward!=p->control.forward || side!=p->control.side ||
       ((forward || side) && yaw!=p->control.yaw) || jump) {
        p->control=(LanMove){.id=p->control.id+1,.yaw=yaw,.forward=forward,.side=side,.sprint=sprint,.duck=duck};
    }
    l->outgoing.move_id=p->control.id;
    if(jump) p->jump_pending=p->jumped=1;
    if(!p->running) {
        p->game=*g; p->running=1;
        p->offset_x=p->offset_y=p->offset_z=0;
    }

    float decay=expf(-dt*16);
    p->offset_x*=decay; p->offset_y*=decay; p->offset_z*=decay;
    /* Em interrupcoes longas, limita o quanto a camera pode se afastar. */
    if(l->snapshot_age>.35f) { p->time=0; p->jump_pending=0; return; }
    p->time+=dt;
    while(p->time>=LAN_TICK) {
        p->time-=LAN_TICK;
        p->control.step++;
        LanMove move=p->control;
        move.jump=p->jump_pending; p->jump_pending=0;
        p->history[p->next]=move;
        p->next=(p->next+1)%LAN_MOVE_HISTORY;
        if(p->count<LAN_MOVE_HISTORY) p->count++;
        simulate_move(&p->game,w,move);
    }
}

static void reconcile_motion(Lan *l,const Game *g,const World *w,const Enemies *e,
                             uint32_t move_id,uint32_t steps,int reset) {
    LanPrediction *p=&l->prediction;
    if(reset || !p->running || !can_predict(l,g,e)) {
        p->running=0; p->count=0; p->time=0; p->jump_pending=0;
        return;
    }
    Game predicted=*g;
    unsigned start=(p->next+LAN_MOVE_HISTORY-p->count)%LAN_MOVE_HISTORY;
    while(p->count) {
        LanMove m=p->history[start];
        if((int32_t)(m.id-move_id)>0 || (m.id==move_id && m.step>steps)) break;
        start=(start+1)%LAN_MOVE_HISTORY;
        p->count--;
    }
    for(unsigned i=0;i<p->count;i++)
        simulate_move(&predicted,w,p->history[(start+i)%LAN_MOVE_HISTORY]);

    float dx=p->game.x+p->offset_x-predicted.x;
    float dy=p->game.y+p->offset_y-predicted.y;
    float dz=p->game.z+p->offset_z-predicted.z;
    if(hypotf(dx,dz)>.85f || fabsf(dy)>.75f) dx=dy=dz=0;
    p->offset_x=dx; p->offset_y=dy; p->offset_z=dz;
    p->game=predicted;
}

Game lan_view_game(const Lan *l,const Game *g,const World *w) {
    Game view=*g;
    const LanPrediction *p=&l->prediction;
    if(l->role!=LAN_GUEST || !p->running) return view;
    view.x=p->game.x; view.y=fmaxf(EYE_HEIGHT,p->game.y+p->offset_y);
    view.z=p->game.z; view.bob=p->game.bob; view.motion=p->game.motion; view.run_pose=p->game.run_pose;
    view.crouch=p->game.crouch; view.slide=p->game.slide;
    float x=view.x+p->offset_x,z=view.z+p->offset_z;
    if(!stance_blocked(w,x,view.y,z,PLAYER_RADIUS,view.crouch)) { view.x=x; view.z=z; }
    return view;
}

enum { PEER_OFFLINE, PEER_OK, PEER_INVALID, PEER_FULL };

/* Um byte de mascara por oito bytes. Quadros independentes, sem perda de
   precisao. Se a mascara nao compensar, use o formato integral. */
static void compact_frame(Wire *w,unsigned char *out) {
    size_t n=w->pos;
    Wire packed={out,4,n,0,1};
    word(&packed,PACKED_SIGNATURE); word(&packed,(uint32_t)(n-8));
    size_t j=packed.pos;
    for(size_t i=8;i<n;) {
        if(j>=n) return;
        size_t index=j++;
        unsigned mask=0;
        for(unsigned bit=1;bit<=128 && i<n;bit<<=1,i++) {
            if(!w->data[i]) continue;
            if(j>=n) return;
            mask|=bit; out[j++]=w->data[i];
        }
        out[index]=(unsigned char)mask;
    }
    if(j<n) { memcpy(w->data+4,out+4,j-4); w->pos=j; }
}
static int expand_frame(Wire *w,unsigned char *out) {
    size_t n=word(w,0);
    if(!w->valid || n>LAN_FRAME-8 || n<4) return 0;
    for(size_t i=0;i<n;) {
        if(w->pos>=w->end) return 0;
        unsigned mask=w->data[w->pos++];
        for(unsigned bit=1;bit<=128 && i<n;bit<<=1,i++) {
            if((mask&bit) && w->pos>=w->end) return 0;
            out[i]=(mask&bit)?w->data[w->pos++]:0;
        }
    }
    if(w->pos!=w->end) return 0;
    *w=(Wire){out,0,n,1,1};
    return 1;
}
static int receive_frame(Lan *l,LanPeer *p,int slot,Game *g,World *world,Enemies *e) {
    Wire w={p->rx,0,p->used,1,1};
    uint32_t size=word(&w,0);
    if(size<8 || size>LAN_FRAME) return PEER_INVALID;
    if(p->used<size) return PEER_OK;
    w.end=size;
    uint32_t signature=word(&w,0);
    if(l->role==LAN_HOST && signature==INPUT_SIGNATURE) {
        uint32_t echo=word(&w,0);
        LanInput i={0}; wire_input(&w,&i);
        if(!w.valid || w.pos!=size) return PEER_INVALID;
        if(echo && echo==p->probe && p->measuring) {
            double sample=fmax(1,fmin(65535,milliseconds()-p->probe_time));
            p->ping_ms=p->ping_ms?.75*p->ping_ms+.25*sample:sample;
            l->ping[slot]=(unsigned)(p->ping_ms+.5);
            p->measuring=0;
        }
        apply_input(&p->incoming,i);
        if(!l->versus && !l->members[slot].active) horde_spawn(l,world,slot);
        l->members[slot].active=1;
    } else if(l->role==LAN_GUEST && (signature==SNAPSHOT_SIGNATURE || signature==PACKED_SIGNATURE)) {
        if(signature==PACKED_SIGNATURE && !expand_frame(&w,l->scratch)) return PEER_INVALID;
        uint32_t probe=word(&w,0);
        if(probe!=p->probe) { p->probe=probe; p->echo=probe; }
        int was_held=grapple_busy(e)||g->frenzy||infection_warning(g)||g->special>=2;
        int dead=e->health<=0, old_side=l->members[l->slot].side;
        uint32_t epoch=l->match_epoch, move_id=0, steps=0;
        wire_snapshot(&w,l,0,world,e,&move_id,&steps);
        if(!w.valid || w.pos!=w.end) return PEER_INVALID;
        const LanMember *local=&l->members[l->slot];
        *g=local->game; use_player(e,local->player);
        int held=grapple_busy(e)||g->frenzy||infection_warning(g)||g->special>=2;
        int redeploy=l->versus && ((dead && e->health>0) || epoch!=l->match_epoch || old_side!=local->side);
        if(!l->ready || redeploy || (was_held&&!held)) {
            l->aim_yaw=g->yaw; l->aim_pitch=g->pitch;
        }
        if(!held) {
            g->yaw=l->aim_yaw; g->pitch=l->aim_pitch;
        }
        int reset=redeploy || !l->ready || epoch!=l->match_epoch;
        refresh_motion(l,e,reset);
        l->ready=1;
        reconcile_motion(l,g,world,e,move_id,steps,reset);
        session_status(l);
    } else if(l->role==LAN_GUEST && signature==FULL_SIGNATURE && size==8) {
        return PEER_FULL;
    } else return PEER_INVALID;
    p->idle=0;
    p->used-=size;
    memmove(p->rx,p->rx+size,p->used);
    return PEER_OK;
}

static void enqueue(Lan *l,LanPeer *p,int slot,World *world,Enemies *e) {
    Wire w={p->tx,4,sizeof p->tx,0,1};
    word(&w,l->role==LAN_HOST?SNAPSHOT_SIGNATURE:INPUT_SIGNATURE);
    if(l->role==LAN_HOST) {
        double now=milliseconds();
        if(!p->probe || now-p->probe_time>=(p->measuring?4000:500)) {
            if(!++p->probe) p->probe=1;
            p->measuring=1; p->probe_time=now;
        }
        word(&w,p->probe);
        p->pending_epoch=l->match_epoch; p->pending_damage=world->damage_id;
        wire_snapshot(&w,l,slot,world,e,&p->applied_move,&p->applied_steps);
    } else {
        word(&w,p->echo); p->echo=0;
        p->held=l->outgoing.actions&(LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT);
        p->forward=l->outgoing.forward; p->side=l->outgoing.side;
        wire_input(&w,&l->outgoing);
        l->prediction.jumped=0;
        l->outgoing.actions=l->outgoing.interact=l->outgoing.buy=l->outgoing.equip=l->outgoing.arrange=l->outgoing.choose=0;
    }
    if(!w.valid) return;
    if(l->role==LAN_HOST) compact_frame(&w,l->scratch);
    p->length=w.pos; p->sent=0;
    w.pos=0; word(&w,(uint32_t)p->length);
}

static int poll_peer(Lan *l,int slot,Game *g,World *world,Enemies *e,float dt) {
    LanPeer *p=&l->peers[slot];
    p->idle+=dt; p->send_clock+=dt;
    if(p->idle>8) return PEER_OFFLINE;
    Sock s=(Sock)p->socket;
    for(int round=0;round<8;round++) {
        int n=recv(s,(char *)p->rx+p->used,(int)(sizeof p->rx-p->used),0);
        if(n==0 || (n<0 && !pending())) return PEER_OFFLINE;
        if(n<0) break;
        p->used+=(size_t)n;
        while(p->used>=4) {
            size_t before=p->used;
            int result=receive_frame(l,p,slot,g,world,e);
            if(result!=PEER_OK) return result;
            if(before==p->used) break;
        }
    }
    int replaceable=l->role==LAN_HOST && p->sent==0;
    /* Nao esperar o proximo envio periodico para uma transicao ou disparo. */
    const LanInput *i=&l->outgoing;
    int urgent=l->role==LAN_GUEST && (p->echo || i->actions!=p->held || i->interact ||
        i->equip || i->arrange || i->choose || i->buy || i->forward!=p->forward || i->side!=p->side);
    float period=l->role==LAN_GUEST?1.f/60:1.f/30;
    if((p->sent==p->length || replaceable) && (urgent || p->send_clock>=period) &&
       (l->role==LAN_GUEST || l->members[slot].active)) {
        enqueue(l,p,slot,world,e); p->send_clock=urgent?0:fmodf(p->send_clock,period);
    }
    if(p->sent<p->length) {
        int n=send(s,(const char *)p->tx+p->sent,(int)(p->length-p->sent),MSG_NOSIGNAL);
        if(n<0 && !pending()) return PEER_OFFLINE;
        if(n>0) p->sent+=(size_t)n;
        if(p->sent==p->length) { p->epoch=p->pending_epoch; p->damage=p->pending_damage; }
    }
    return PEER_OK;
}

void lan_poll(Lan *l,Game *g,World *world,Enemies *e,float dt) {
    if(!l->role) return;
    if(l->role==LAN_HOST) {
        l->members[0].game=*g;
        l->members[0].player=player_state(e);
        accept_guests(l);
        l->ready=0;
        for(int i=1;i<LAN_PLAYERS;i++) {
            if((Sock)l->peers[i].socket==BAD) continue;
            if(poll_peer(l,i,g,world,e,dt)!=PEER_OK) drop_guest(l,e,i);
            l->ready|=l->members[i].active;
        }
        session_status(l);
        return;
    }

    l->elapsed+=dt;
    if(l->connecting) {
        Sock s=(Sock)l->peers[0].socket;
        fd_set writes,errors; FD_ZERO(&writes); FD_ZERO(&errors); FD_SET(s,&writes); FD_SET(s,&errors);
        struct timeval zero={0,0};
        int n=select((int)s+1,NULL,&writes,&errors,&zero);
        if(n>0) {
            int error=0; SockLength size=sizeof error;
            if(getsockopt(s,SOL_SOCKET,SO_ERROR,(char *)&error,&size)==0 && error==0) {
                connected(&l->peers[0]);
                l->connecting=0; l->connected=1;
                strcpy(l->status,"LAN: sincronizando...");
            } else drop_client(l,"LAN: conexao recusada. Confira IP e firewall.");
        } else if(l->elapsed>8) drop_client(l,"LAN: tempo de conexao esgotado.");
    }
    if(!l->connected) return;
    world->clock=fmodf(world->clock+dt,DAY_TIME);
    world_debris(world,dt);
    l->snapshot_age+=dt;
    predict_motion(l,g,world,e,dt);
    int result=poll_peer(l,0,g,world,e,dt);
    if(result==PEER_INVALID) drop_client(l,"LAN: dados invalidos ou versao diferente.");
    else if(result==PEER_FULL) drop_client(l,"LAN: sala cheia (16 pessoas).");
    else if(result==PEER_OFFLINE) drop_client(l,"LAN: conexao encerrada.");
}

static void player_step(Enemies *e,World *w,Game *g,Game *other,const LanInput *i,float dt,
                        Combatant players[],int count) {
    if(g->fallen || grapple_busy(e) || e->health<=0 || g->frenzy || infection_warning(g))
        melee_update(e,w,g,players,count,dt,0,0);
    if(g->fallen) return;
    g->duck=(i->actions&LAN_DUCK) && !grapple_busy(e) && !g->frenzy && !infection_warning(g);
    if(grapple_busy(e) || g->frenzy || infection_warning(g) || e->health<=0) g->slide=0;
    g->sprint=(i->actions&LAN_SPRINT) && !grapple_busy(e) && !g->frenzy;
    if(e->health>0) {
        loot_collect(e,g);
        if(!grapple_busy(e)) {
            int was_frenzied=g->frenzy;
            if(infection_tick(e,g,other,w,i->interact,dt)) {
                grapple_update(e,w,g,dt);
                return;
            }
            if(i->buy && e->wave.rest>0) {
                int item=(int)i->buy-1;
                if(item>=2*WEAPONS) campaign_buy_trap(e,g,w,item-2*WEAPONS);
                else if(world_weapon_allowed(w,item%WEAPONS)) game_buy(g,item);
            }
            game_arrange(g,w,i->arrange);
            if(i->actions&LAN_FISTS) game_melee(g,w);
            if(i->equip) game_select(g,w,(int)i->equip-1);
            g->yaw=i->yaw; g->pitch=i->pitch;
            melee_update(e,w,g,players,count,dt,(i->actions&(LAN_FIRE|LAN_AUTO_FIRE))!=0,(i->actions&(LAN_ALT|LAN_ALT_PRESS))!=0);
            if(g->special>=2) { g->kick_pending=0; g->kick_left=0; return; }
            if(i->actions&LAN_RELOAD) game_reload(g);
            if(!g->fists && ((i->actions&LAN_FIRE) || ((i->actions&LAN_AUTO_FIRE) && g->weapon==RIFLE))) enemies_fire_team(e,g,w,players,count);
            if(i->interact && !was_frenzied && !g->special) enemies_interact(e,g,w);
            game_update(g,w,dt,i->forward,i->side,(i->actions&LAN_JUMP)!=0);
        } else {
            for(unsigned tap=0;tap<i->interact;tap++) {
                grapple_input(e,1);
                grapple_input(e,0);
            }
            game_update(g,w,dt,0,0,0);
        }
    }
    kick_team(e,g,w,players,count);
    grapple_update(e,w,g,dt);
}

static int body_reachable(const World *w,const Game *player,const Game *body,float range) {
    float dx=body->x-player->x, dz=body->z-player->z;
    float distance=hypotf(dx,dz);
    if(distance>range || fabsf(player->y-body->y)>.46f) return 0;
    int steps=(int)(distance/.10f)+1;
    for(int i=0;i<=steps;i++) {
        float t=(float)i/steps;
        if(world_player_blocked(w,player->x+dx*t,player->y,player->z+dz*t,.06f)) return 0;
    }
    return 1;
}

static int downed(const LanMember *m) {
    return m->active && m->player.health<=0 &&
           (m->player.grab.state==GRAB_NONE || m->player.grab.state==GRAB_DEAD);
}

static int rescue_target(const Lan *l,const World *w,const Game *player,int rescuer) {
    int target=-1;
    float best=1.65f;
    for(int i=0;i<LAN_PLAYERS;i++) {
        const LanMember *body=&l->members[i];
        if(!downed(body) || body->drag_owner ||
           (body->reviver && body->reviver!=rescuer+1)) continue;
        float distance=hypotf(body->game.x-player->x,body->game.z-player->z);
        if(distance<=best && body_reachable(w,player,&body->game,best)) {
            best=distance;
            target=i;
        }
    }
    return target;
}

int lan_rescue_target(const Lan *l,const World *w,const Game *player) {
    return l->ready?rescue_target(l,w,player,l->slot):-1;
}

int lan_dragged_body(const Lan *l,int rescuer) {
    for(int i=0;i<LAN_PLAYERS;i++)
        if(l->members[i].active && l->members[i].drag_owner==rescuer+1) return i;
    return -1;
}

static void revive_player(Game *body,LanPlayer *player) {
    *player=(LanPlayer){.health=50,.grab={.owner=-1,.cooldown=3}};
    body->vy=0; body->grounded=1;
    body->torn=body->frenzy=body->taps=0; body->frenzy_age=0;
    if(body->infected) body->infection_clock=fmaxf(5,body->infection_clock);
}

static void drag_body(Game *body,const Game *player,const World *w,float dt) {
    float dx=player->x-body->x, dz=player->z-body->z;
    float distance=hypotf(dx,dz);
    if(distance<=.8f) return;
    float fraction=fminf(3.4f*dt,distance-.8f)/distance;
    float x=body->x+dx*fraction, z=body->z+dz*fraction;
    if(!world_player_blocked(w,x,body->y,body->z,PLAYER_RADIUS)) body->x=x;
    if(!world_player_blocked(w,body->x,body->y,z,PLAYER_RADIUS)) body->z=z;
    if(w->map==MAP_MANSION) game_move(body,w,dt,0,0,0);
}

static int can_rescue(const LanMember *m) {
    return m->active && !m->game.fallen && m->player.health>0 &&
           m->player.grab.state==GRAB_NONE && !m->game.frenzy && !infection_warning(&m->game);
}

static void rescue_step(Lan *l,const World *w,LanInput inputs[],float dt) {
    /* Libera corpos antes de aceitar uma nova acao de outro jogador. */
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *body=&l->members[i];
        int owner=body->drag_owner?body->drag_owner:body->reviver;
        if(!owner) continue;
        const LanMember *helper=&l->members[owner-1];
        int held=body->drag_owner || (inputs[owner-1].actions&LAN_REVIVE);
        float range=body->drag_owner?2.7f:1.65f;
        if(!downed(body) || !can_rescue(helper) || !held ||
           !body_reachable(w,&helper->game,&body->game,range))
            clear_rescue(body);
    }

    for(int i=0;i<LAN_PLAYERS;i++) {
        const LanMember *helper=&l->members[i];
        if(!can_rescue(helper)) continue;
        LanInput *input=&inputs[i];
        int dragged=lan_dragged_body(l,i);
        int target=-1;
        for(int j=0;j<LAN_PLAYERS;j++)
            if(l->members[j].reviver==i+1) target=j;
        if(dragged<0 && target<0) target=rescue_target(l,w,&helper->game,i);

        if(input->actions&LAN_DRAG) {
            if(dragged>=0) {
                clear_rescue(&l->members[dragged]);
                continue;
            }
            if(target>=0) {
                clear_rescue(&l->members[target]);
                l->members[target].drag_owner=i+1;
                dragged=target;
            }
        }
        if(dragged>=0) {
            float scale=.5f/fmaxf(1,hypotf(input->forward,input->side));
            input->forward*=scale; input->side*=scale;
            input->actions&=~(LAN_JUMP|LAN_SPRINT|LAN_DUCK);
            drag_body(&l->members[dragged].game,&helper->game,w,dt);
        } else if(target>=0) {
            input->interact=0;
            if(!(input->actions&LAN_REVIVE)) continue;
            LanMember *body=&l->members[target];
            body->reviver=i+1;
            body->revive_progress+=dt;
            if(body->revive_progress>=LAN_REVIVE_SECONDS) {
                revive_player(&body->game,&body->player);
                clear_rescue(body);
            }
        }
    }
}

int lan_grabbed_player(const Lan *l,int attacker) {
    for(int i=0;i<LAN_PLAYERS;i++)
        if(l->members[i].active && l->members[i].player.grab.attacker==attacker+1) return i;
    return -1;
}

static int infection_target(const Lan *l,int slot) {
    if(lan_grabbed_player(l,slot)>=0) return -1;
    const Game *source=&l->members[slot].game;
    int target=-1;
    float best=INFINITY;
    for(int i=0;i<LAN_PLAYERS;i++) {
        const LanMember *m=&l->members[i];
        if(i==slot || m->game.fallen || !m->active || m->player.health<=0 || m->game.frenzy ||
           m->player.grab.state!=GRAB_NONE || m->player.grab.cooldown>0) continue;
        float distance=hypotf(source->x-m->game.x,source->z-m->game.z);
        if(distance<best) { best=distance; target=i; }
    }
    return target;
}

static void update_player_grabs(Lan *l,const World *w,Enemies *e,float dt) {
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *victim=&l->members[i];
        if(!victim->active || !victim->player.grab.attacker) continue;
        LanMember *captor=&l->members[victim->player.grab.attacker-1];
        int holding=captor->active && captor->player.health>0 && captor->player.grab.state==GRAB_NONE;
        use_player(e,victim->player);
        grapple_update_player(e,w,&victim->game,holding?&captor->game:NULL,dt);
        victim->player=player_state(e);
    }
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *captor=&l->members[i];
        if(!captor->active || captor->player.health<=0 || !captor->game.frenzy ||
           captor->player.grab.state!=GRAB_NONE) continue;
        int target=infection_target(l,i);
        if(target<0) continue;
        LanMember *victim=&l->members[target];
        use_player(e,victim->player);
        if(grapple_try_player(e,w,&victim->game,&captor->game,i)) {
            victim->player=player_state(e);
            for(int j=0;j<LAN_PLAYERS;j++) {
                LanMember *body=&l->members[j];
                if(body->drag_owner==target+1 || body->reviver==target+1) clear_rescue(body);
            }
        }
    }
}

static void update_players(Lan *l,World *w,Enemies *e,const LanInput inputs[],float dt,
                           Combatant players[],int count) {
    float initial[MAX_HOUSES], next[MAX_HOUSES];
    for(int j=0;j<w->house_count;j++) initial[j]=next[j]=w->houses[j].door;
    int *shared_ammo=l->members[0].game.ammo_taken;
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *m=&l->members[i];
        if(!m->active) continue;
        if(i) memcpy(m->game.ammo_taken,shared_ammo,sizeof m->game.ammo_taken);
        m->player.feedback=fmaxf(0,m->player.feedback-dt);
        m->player.hurt=fmaxf(0,m->player.hurt-dt);
        use_player(e,m->player);
        int target=m->game.infected?infection_target(l,i):-1;
        player_step(e,w,&m->game,target>=0?&l->members[target].game:NULL,&inputs[i],dt,players,count);
        m->player=player_state(e);
        if(i) memcpy(shared_ammo,m->game.ammo_taken,sizeof m->game.ammo_taken);
        for(int j=0;j<w->house_count;j++) {
            if(w->houses[j].door!=initial[j]) next[j]=w->houses[j].door;
            w->houses[j].door=initial[j];
        }
    }

    for(int j=0;j<w->house_count;j++) {
        House *h=&w->houses[j]; h->door=next[j];
        for(int i=0;i<LAN_PLAYERS;i++) {
            const LanMember *m=&l->members[i];
            if(m->active && door_blocked(h,h->door,m->game.x,m->game.z,PLAYER_RADIUS+.02f))
                h->door=initial[j];
        }
        for(int i=0;i<MAX_ZOMBIES;i++) {
            const Zombie *z=&e->zombies[i];
            if(z->state!=Z_UNUSED && z->state!=Z_DEAD && door_blocked(h,h->door,z->x,z->z,.35f))
                h->door=initial[j];
        }
    }
}

static void change_route(Lan *l,World *w,Enemies *e,MapId map) {
    float sky_time=w->clock;
    world_load(w,map); w->clock=sky_time;
    e->campaign=(Campaign){0};
    memset(e->zombies,0,sizeof e->zombies);
    memset(e->loot,0,sizeof e->loot);
    memset(e->dirt,0,sizeof e->dirt);
    e->impact_cursor=0;
    e->dirt_cursor=0; e->nav_valid=0; e->nav_left=0;
    if(e->wave.number<1000000) e->wave.number++;
    e->wave.pending=6+3*(e->wave.number-1)+3*(e->wave.players-1);
    e->wave.rest=30; e->wave.entry=1; e->wave.votes=0; e->spawning=0; e->spawn_left=.5f;
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *m=&l->members[i];
        if(!m->active) continue;
        horde_spawn(l,w,i);
        m->game.y=EYE_HEIGHT;
        m->game.slide=m->game.crouch=0;
        m->game.special=m->game.hooked=m->game.strike=0; m->game.punch=0;
        m->game.fallen=m->game.running_jump=m->game.kick_pending=0; m->game.kick_left=0;
        m->game.vy=0; m->game.grounded=1; m->game.torn=0;
        m->game.frenzy=m->game.taps=0; m->game.frenzy_age=0;
        if(m->game.infected) m->game.infection_clock=fmaxf(5,m->game.infection_clock);
        m->player.grab=(Grapple){.owner=-1,.cooldown=2};
        if(m->player.health<=0) m->player.health=50;
        m->player.feedback=m->player.hurt=0;
        clear_rescue(m);
        if(!world_weapon_allowed(w,m->game.weapon)) {
            int slot=game_next(&m->game,w,-1);
            if(slot<0) m->game.fists=1;
            else game_select(&m->game,w,slot);
        }
    }
    l->match_epoch++;
}

#include "versus.inc"

void lan_host_step(Lan *l,Game *host,World *world,Enemies *e,const LanInput *input,float dt) {
    LanMember *local=&l->members[0];
    if(input->actions&LAN_RESET) {
        if(l->versus) { versus_start(l,host,world,e); return; }
        int waves=e->wave.enabled;
        world_init(world); game_init(host); enemies_init(e,(unsigned)time(NULL));
        for(int i=0;i<LAN_PLAYERS;i++) {
            int active=l->members[i].active;
            init_member(&l->members[i],i);
            l->members[i].active=active;
            l->peers[i].incoming=(LanInput){.yaw=-90};
        }
            l->match_epoch++;
        for(int j=1;j<LAN_PLAYERS;j++) if(l->members[j].active) horde_spawn(l,world,j);
        if(waves) wave_start(e);
        return;
    }

    world->clock=fmodf(world->clock+dt,DAY_TIME);
    local->active=1; local->game=*host; local->player=player_state(e);
    LanInput inputs[LAN_PLAYERS]={*input};
    Game *players[LAN_PLAYERS]={0}, *alive[LAN_PLAYERS]={0};
    unsigned choices[LAN_PLAYERS]={0};
    unsigned votes=0, mask=0;
    int survivors=0;
    for(int i=0;i<LAN_PLAYERS;i++) {
        if(!l->members[i].active) continue;
        players[i]=&l->members[i].game;
        players[i]->slot=i;
        mask|=1u<<i;
        if(l->members[i].player.health>0) { alive[i]=players[i]; survivors++; }
        if(i) {
            LanPeer *peer=&l->peers[i];
            LanInput *incoming=&peer->incoming;
            inputs[i]=*incoming;
            if(peer->applied_move!=incoming->move_id) {
                peer->applied_move=incoming->move_id; peer->applied_steps=0;
            }
            peer->applied_steps++;
            if(peer->idle>.35f) {
                inputs[i].forward=inputs[i].side=0;
                inputs[i].actions&=~(LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT);
            }
            incoming->actions&=LAN_AUTO_FIRE|LAN_REVIVE|LAN_SPRINT|LAN_DUCK|LAN_ALT;
            incoming->interact=incoming->buy=incoming->equip=incoming->arrange=incoming->choose=0;
        }
        if(inputs[i].actions&LAN_VOTE) votes|=1u<<i;
        if(inputs[i].actions&LAN_ROUTE_A) choices[i]=1;
        if(inputs[i].actions&LAN_ROUTE_B) choices[i]=2;
    }
    for(int i=0;i<LAN_PLAYERS;i++) if(!players[i] || (alive[i] && !alive[i]->fallen))
        e->zombies[MAX_ZOMBIES+i].state=Z_UNUSED;
    for(int i=0;i<BODY_COUNT;i++) {
        int owner=e->zombies[i].tethered;
        if(owner && (!alive[owner-1] || alive[owner-1]->hooked!=i+1)) e->zombies[i].tethered=0;
    }
    if(l->versus) {
        versus_tick(l,world,e,inputs,dt);
        *host=local->game; use_player(e,local->player);
        return;
    }
    campaign_update(e,world,alive,LAN_PLAYERS,dt);
    if(survivors) wave_tick(e,world,players,LAN_PLAYERS,votes,dt);
    if(e->campaign.phase!=ROUTE_PLAY) {
        MapId selected=campaign_vote(e,choices,mask,dt);
        if(selected!=MAP_HOME) change_route(l,world,e,selected);
        *host=local->game; use_player(e,local->player);
        return;
    }
    rescue_step(l,world,inputs,dt);
    Combatant team[LAN_PLAYERS];
    int count=0;
    for(int i=0;i<LAN_PLAYERS;i++) if(l->members[i].active) {
        LanMember *member=&l->members[i];
        team[count++]=(Combatant){&member->game,&member->player.grab,
                                  &member->player.health,&member->player.hurt};
    }
    update_players(l,world,e,inputs,dt,team,count);
    update_player_grabs(l,world,e,dt);
    enemies_update_team(e,world,team,count,dt);
    *host=local->game;
    use_player(e,local->player);
}
