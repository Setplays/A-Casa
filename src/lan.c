/* TCP local, com frames limitados e serializacao explicita independente do ABI. */
#include "lan.h"
#include <math.h>
#include <stdlib.h>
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

static uint32_t word(Wire *w, uint32_t value) {
    if(w->pos+4>w->end) { w->valid=0; return 0; }
    unsigned char *p=w->data+w->pos;
    w->pos+=4;
    if(w->read) return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
    p[0]=(unsigned char)(value>>24); p[1]=(unsigned char)(value>>16);
    p[2]=(unsigned char)(value>>8); p[3]=(unsigned char)value;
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

enum { INPUT_SIGNATURE=0x41430301u, SNAPSHOT_SIGNATURE=0x41430302u };

#define F(v) number(w,&(v))
#define I(v) do { uint32_t n=word(w,w->read?0:(uint32_t)(v)); if(w->read) (v)=n; } while(0)
static void wire_input(Wire *w,LanInput *i) {
    F(i->yaw); F(i->pitch); F(i->forward); F(i->side); I(i->actions); I(i->interact); I(i->buy); I(i->equip);
}
static void wire_game(Wire *w,Game *g) {
    F(g->x); F(g->y); F(g->z); F(g->yaw); F(g->pitch); F(g->bob);
    F(g->flash_left); F(g->reload_left); F(g->chimney);
    I(g->magazine); I(g->reserve); I(g->reloading);
    for(int j=0;j<MAX_HOUSES;j++) I(g->ammo_taken[j]);
    I(g->weapon); I(g->owned); I(g->wallet);
    I(g->infected); I(g->frenzy); I(g->torn); I(g->episodes); I(g->taps); F(g->infection_clock);
    if(g->weapon<0||g->weapon>=WEAPONS) w->valid=0;
}
static void wire_grab(Wire *w,Grapple *q) {
    I(q->state); I(q->owner); I(q->taps); F(q->age); F(q->pulse); F(q->blood);
}
static void wire_snapshot(Wire *w,Lan *l,Game *g,World *world,Enemies *e) {
    wire_game(w,&l->remote); wire_game(w,g);
    int host_health=w->read?0:e->health;
    I(host_health);
    I(l->fallen_player); I(l->drag_owner); F(l->revive_progress);
    if(w->read) l->remote_health=host_health;
    LanPlayer *p=&l->guest;
    I(p->health); I(p->last_headshot); F(p->feedback); F(p->hurt);
    wire_grab(w,&p->grab);
    for(int j=0;j<world->house_count;j++) F(world->houses[j].door);
    I(e->spawning); I(e->kills);
    I(e->wave.enabled); I(e->wave.number); I(e->wave.pending); I(e->wave.votes);
    I(e->wave.players); F(e->wave.rest);
    for(int i=0;i<MAX_LOOT;i++) {
        Loot *drop=&e->loot[i]; I(drop->cash); I(drop->vaccine);
        if(drop->cash||drop->vaccine) { F(drop->x); F(drop->z); }
    }
    for(int j=0;j<MAX_ZOMBIES;j++) {
        Zombie *z=&e->zombies[j]; I(z->state);
        if(z->state==Z_UNUSED) continue;
        F(z->x); F(z->z); F(z->yaw); F(z->age); F(z->phase); F(z->flash);
        F(z->death_lean); F(z->death_y); F(z->grab_pose); F(z->bite_pose); F(z->knock_pose);
        I(z->crippled); I(z->kind); I(z->legs); I(z->held); I(z->severed); F(z->stun);
        if(z->held==2) { F(z->tether_x); F(z->tether_y); F(z->tether_z); }
        if(z->kind<0||z->kind>INFECTIOUS) { z->kind=COMMON; w->valid=0; }
    }
    for(int j=0;j<MAX_DIRT;j++) {
        Dirt *d=&e->dirt[j]; F(d->life);
        if(d->life<=0) continue;
        F(d->x); F(d->y); F(d->z); F(d->size);
    }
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

static void clear_rescue(Lan *l) {
    l->fallen_player=LAN_OFF;
    l->drag_owner=LAN_OFF;
    l->revive_progress=0;
}

static void drop(Lan *l,const char *status) {
    if((Sock)l->socket!=BAD) sock_close((Sock)l->socket);
    l->socket=(uintptr_t)BAD;
    l->connected=l->ready=l->connecting=0;
    l->used=l->sent=l->length=0;
    l->incoming=(LanInput){0}; l->auto_fire=l->revive_held=0;
    clear_rescue(l);
    l->outgoing=(LanInput){0};
    strcpy(l->status,status);
}

static void connected(Lan *l) {
    int on=1;
    setsockopt((Sock)l->socket,IPPROTO_TCP,TCP_NODELAY,(const char *)&on,sizeof on);
    l->connecting=0; l->connected=1; l->idle=0; l->send_clock=0;
    strcpy(l->status,"LAN: sincronizando...");
}

int lan_start(Lan *l,int role,const char *ip,unsigned short port) {
    *l=(Lan){0}; l->listener=l->socket=(uintptr_t)BAD;
#ifdef _WIN32
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data)!=0) return 0;
#endif
    l->role=role;
    l->aim_yaw=-90;
    struct sockaddr_in addr={0};
    addr.sin_family=AF_INET; addr.sin_port=htons(port);
    addr.sin_addr.s_addr=htonl(INADDR_ANY);
    Sock s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    l->socket=(uintptr_t)s;
    if(s==BAD||!nonblocking(s)) goto fail;
    if(role==LAN_HOST) {
#ifndef _WIN32
        int reuse=1;
        setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof reuse);
#endif
        if(bind(s,(struct sockaddr *)&addr,sizeof addr)!=0 || listen(s,1)!=0) goto fail;
        l->listener=l->socket; l->socket=(uintptr_t)BAD;
        strcpy(l->status,"LAN: aguardando jogador 2");
    } else {
        if(!ip||inet_pton(AF_INET,ip,&addr.sin_addr)!=1) goto fail;
        if(connect(s,(struct sockaddr *)&addr,sizeof addr)==0) connected(l);
        else if(pending()) { l->connecting=1; strcpy(l->status,"LAN: conectando..."); }
        else goto fail;
    }
    return 1;
fail:
    lan_close(l);
    return 0;
}

void lan_close(Lan *l) {
    if(!l->role) return;
    drop(l,"LAN encerrada");
    if((Sock)l->listener!=BAD) sock_close((Sock)l->listener);
    l->listener=(uintptr_t)BAD;
#ifdef _WIN32
    WSACleanup();
#endif
    l->role=LAN_OFF;
}

static void on_accept(Lan *l,Enemies *e) {
    Sock s=accept((Sock)l->listener,NULL,NULL);
    if(s==BAD) return;
    if(!nonblocking(s)) { sock_close(s); return; }
    l->socket=(uintptr_t)s; connected(l);
    game_init(&l->remote);
    l->remote.x=1.4f;
    l->guest=(LanPlayer){0}; l->guest.health=100; l->guest.grab.owner=-1;
    /* Liberar pose do captor de uma sessao anterior. */
    for(int j=0;j<MAX_ZOMBIES;j++) if(j!=e->grab.owner) {
        e->zombies[j].grab_pose=0; e->zombies[j].bite_pose=0; e->zombies[j].knock_pose=0; e->zombies[j].held=e->zombies[j].severed=0;
    }
}

static int receive_frame(Lan *l,Game *g,World *world,Enemies *e) {
    Wire w={l->rx,0,l->used,1,1};
    uint32_t size=word(&w,0);
    if(size<8 || size>LAN_FRAME) return 0;
    if(l->used<size) return 1;
    w.end=size;
    uint32_t signature=word(&w,0);
    if(l->role==LAN_HOST && signature==INPUT_SIGNATURE) {
        LanInput i={0}; wire_input(&w,&i);
        if(w.valid && w.pos==size) {
            l->incoming.yaw=fmodf(i.yaw,360); l->incoming.pitch=fmaxf(-85,fminf(85,i.pitch));
            l->incoming.forward=fmaxf(-1,fminf(1,i.forward)); l->incoming.side=fmaxf(-1,fminf(1,i.side));
            l->incoming.actions|=i.actions&(LAN_JUMP|LAN_FIRE|LAN_RELOAD|LAN_VOTE|LAN_DRAG);
            l->auto_fire=(i.actions&LAN_AUTO_FIRE)!=0;
            l->revive_held=(i.actions&LAN_REVIVE)!=0;
            if(i.buy && i.buy<=2*WEAPONS) l->incoming.buy=i.buy;
            if(i.equip && i.equip<=WEAPONS) l->incoming.equip=i.equip;
            if(i.interact>QTE_TAPS) i.interact=QTE_TAPS;
            l->incoming.interact+=i.interact;
            if(l->incoming.interact>QTE_TAPS) l->incoming.interact=QTE_TAPS;
        }
    } else if(l->role==LAN_GUEST && signature==SNAPSHOT_SIGNATURE) {
        int was_held=grapple_busy(e)||g->frenzy;
        wire_snapshot(&w,l,g,world,e);
        if(w.valid && w.pos==size) {
            Game host=*g; *g=l->remote; l->remote=host;
            e->grab=l->guest.grab; e->health=l->guest.health;
            e->feedback=l->guest.feedback; e->hurt=l->guest.hurt;
            e->last_headshot=l->guest.last_headshot;
            if(!l->ready || (was_held&&!grapple_busy(e)&&!g->frenzy)) {
                l->aim_yaw=g->yaw; l->aim_pitch=g->pitch;
            }
            if(!grapple_busy(e) && !g->frenzy) {
                g->yaw=l->aim_yaw; g->pitch=l->aim_pitch;
            }
        }
    } else return 0;
    if(!w.valid || w.pos!=size) return 0;
    l->idle=0; l->ready=1;
    strcpy(l->status,"LAN: 2 jogadores conectados");
    l->used-=size;
    memmove(l->rx,l->rx+size,l->used);
    return 1;
}

static void enqueue(Lan *l,Game *g,World *world,Enemies *e) {
    Wire wire={l->tx,4,sizeof l->tx,0,1};
    word(&wire,l->role==LAN_HOST?SNAPSHOT_SIGNATURE:INPUT_SIGNATURE);
    if(l->role==LAN_HOST) wire_snapshot(&wire,l,g,world,e);
    else {
        wire_input(&wire,&l->outgoing);
        l->outgoing.actions=l->outgoing.interact=l->outgoing.buy=l->outgoing.equip=0;
    }
    if(!wire.valid) return;
    l->length=wire.pos; l->sent=0;
    wire.pos=0; word(&wire,(uint32_t)l->length);
}

void lan_poll(Lan *l,Game *g,World *world,Enemies *e,float dt) {
    if(!l->role) return;
    l->elapsed+=dt;
    if(l->connecting) {
        Sock s=(Sock)l->socket;
        fd_set writes, errors; FD_ZERO(&writes); FD_ZERO(&errors); FD_SET(s,&writes); FD_SET(s,&errors);
        struct timeval zero={0,0};
        int n=select((int)s+1,NULL,&writes,&errors,&zero);
        if(n>0) {
            int error=0; SockLength size=sizeof error;
            if(getsockopt(s,SOL_SOCKET,SO_ERROR,(char *)&error,&size)==0 && error==0) connected(l);
            else drop(l,"LAN: conexao recusada. Confira IP e firewall.");
        } else if(l->elapsed>8) drop(l,"LAN: tempo de conexao esgotado.");
    }
    if(l->role==LAN_HOST && !l->connected) on_accept(l,e);
    if(!l->connected) return;
    l->idle+=dt;
    l->send_clock+=dt;
    if(l->idle>8) goto disconnected;
    Sock s=(Sock)l->socket;
    for(int round=0;round<8;round++) {
        int n=recv(s,(char *)l->rx+l->used,(int)(sizeof l->rx-l->used),0);
        if(n==0 || (n<0 && !pending())) goto disconnected;
        if(n<0) break;
        l->used+=(size_t)n;
        while(l->used>=4) {
            size_t before=l->used;
            if(!receive_frame(l,g,world,e)) { drop(l,"LAN: dados invalidos ou versao diferente."); return; }
            if(before==l->used) break;
        }
    }
    if(l->sent==l->length && l->send_clock>=1.0f/30 && (l->ready || l->role==LAN_GUEST)) {
        enqueue(l,g,world,e); l->send_clock=0;
    }
    if(l->sent<l->length) {
        int n=send(s,(const char *)l->tx+l->sent,(int)(l->length-l->sent),MSG_NOSIGNAL);
        if(n<0 && !pending()) goto disconnected;
        if(n>0) l->sent+=(size_t)n;
    }
    return;
disconnected:
    if(l->role==LAN_HOST && e->grab.owner!=l->guest.grab.owner &&
       l->guest.grab.owner>=0 && l->guest.grab.owner<MAX_ZOMBIES) {
        Zombie *z=&e->zombies[l->guest.grab.owner];
        z->grab_pose=z->bite_pose=z->knock_pose=0; z->held=z->severed=0;
    }
    drop(l,l->role==LAN_HOST?"LAN: aguardando jogador 2":"LAN: conexao encerrada. Saia com Q.");
}

static LanPlayer player_state(const Enemies *e) {
    return (LanPlayer){e->grab,e->health,e->last_headshot,e->feedback,e->hurt};
}

static void use_player(Enemies *e,LanPlayer p) {
    e->grab=p.grab; e->health=p.health; e->last_headshot=p.last_headshot;
    e->feedback=p.feedback; e->hurt=p.hurt;
}

static void player_step(Enemies *e,World *w,Game *g,Game *other,const LanInput *i,float dt) {
    if(e->health>0) {
        if(e->wave.enabled) loot_collect(e,g);
        if(!grapple_busy(e)) {
            if(infection_tick(e,g,other,w,i->interact,dt)) return;
            if(i->buy && e->wave.rest>0) game_buy(g,(int)i->buy-1);
            if(i->equip) game_equip(g,(int)i->equip-1);
            g->yaw=i->yaw; g->pitch=i->pitch;
            if(i->actions&LAN_RELOAD) game_reload(g);
            if((i->actions&LAN_FIRE) || ((i->actions&LAN_AUTO_FIRE) && g->weapon==RIFLE)) enemies_fire(e,g,w);
            if(i->interact) game_interact(g,w);
            game_update(g,w,dt,i->forward,i->side,(i->actions&LAN_JUMP)!=0);
        } else {
            for(unsigned tap=0;tap<i->interact;tap++) {
                grapple_input(e,1);
                grapple_input(e,0);
            }
            game_update(g,w,dt,0,0,0);
        }
    }
    grapple_update(e,w,g,dt);
}

static int body_reachable(const World *w,const Game *player,const Game *body,float range) {
    float dx=body->x-player->x, dz=body->z-player->z;
    float distance=hypotf(dx,dz);
    if(distance>range || player->y>EYE_HEIGHT+.12f) return 0;
    int steps=(int)(distance/.10f)+1;
    for(int i=0;i<=steps;i++) {
        float t=(float)i/steps;
        if(world_blocked(w,player->x+dx*t,player->z+dz*t,.06f)) return 0;
    }
    return 1;
}

int lan_can_rescue(const Lan *l,const World *w,const Game *player) {
    return l->ready && l->fallen_player!=LAN_OFF && l->fallen_player!=l->role &&
           body_reachable(w,player,&l->remote,1.65f);
}

static int downed(LanPlayer player) {
    return player.health<=0 &&
           (player.grab.state==GRAB_NONE || player.grab.state==GRAB_DEAD);
}

static void revive_player(Game *body,LanPlayer *player) {
    *player=(LanPlayer){.health=50,.grab={.owner=-1,.cooldown=3}};
    body->y=EYE_HEIGHT; body->vy=0; body->grounded=1;
    body->torn=body->frenzy=body->taps=0;
    if(body->infected) body->infection_clock=fmaxf(5,body->infection_clock);
}

static void drag_body(Game *body,const Game *player,const World *w,float dt) {
    float dx=player->x-body->x, dz=player->z-body->z;
    float distance=hypotf(dx,dz);
    if(distance<=.8f) return;
    float fraction=fminf(3.4f*dt,distance-.8f)/distance;
    float x=body->x+dx*fraction, z=body->z+dz*fraction;
    if(!world_blocked(w,x,body->z,PLAYER_RADIUS)) body->x=x;
    if(!world_blocked(w,body->x,z,PLAYER_RADIUS)) body->z=z;
}

static void rescue_step(Lan *l,Game *host,const World *w,Enemies *e,
                        LanInput *local,LanInput *remote,float dt) {
    if(!l->ready) { clear_rescue(l); return; }

    LanPlayer host_player=player_state(e);
    int host_down=downed(host_player) && l->guest.health>0;
    int guest_down=downed(l->guest) && host_player.health>0;
    if(!host_down && !guest_down) { clear_rescue(l); return; }
    int fallen=host_down?LAN_HOST:LAN_GUEST;
    if(fallen!=l->fallen_player) clear_rescue(l);
    l->fallen_player=fallen;

    int rescuer=host_down?LAN_GUEST:LAN_HOST;
    Game *body=host_down?host:&l->remote;
    const Game *player=host_down?&l->remote:host;
    const Grapple *grab=host_down?&l->guest.grab:&e->grab;
    LanInput *i=host_down?remote:local;
    if(grab->state!=GRAB_NONE || player->frenzy) {
        l->drag_owner=LAN_OFF; l->revive_progress=0;
        return;
    }

    int in_reach=body_reachable(w,player,body,1.65f);
    if(l->drag_owner && !body_reachable(w,player,body,2.7f)) l->drag_owner=LAN_OFF;
    if(i->actions&LAN_DRAG)
        l->drag_owner=(!l->drag_owner && in_reach)?rescuer:LAN_OFF;

    if(in_reach && !l->drag_owner) i->interact=0;
    if(in_reach && !l->drag_owner && (i->actions&LAN_REVIVE)) {
        l->revive_progress+=dt;
        if(l->revive_progress>=LAN_REVIVE_SECONDS) {
            revive_player(body,host_down?&host_player:&l->guest);
            if(host_down) use_player(e,host_player);
            clear_rescue(l);
        }
        return;
    }

    l->revive_progress=0;
    if(l->drag_owner) {
        float speed_scale=.5f/fmaxf(1,hypotf(i->forward,i->side));
        i->forward*=speed_scale; i->side*=speed_scale;
        i->actions&=~LAN_JUMP;
        drag_body(body,player,w,dt);
    }
}

/* A IA original usa um campo de navegacao. Escolhe um alvo por vez pelo
   inimigo mais proximo e protege a cena quando um jogador esta agarrado. */
static int guest_target(const Lan *l,const Enemies *e,const Game *host) {
    if(!l->ready || l->guest.health<=0) return 0;
    if(e->health<=0) return 1;
    float best=1e9f;
    int selected=0;
    for(int j=0;j<MAX_ZOMBIES;j++) {
        const Zombie *z=&e->zombies[j];
        if(z->state!=Z_WALKING && z->state!=Z_CRAWLING) continue;
        float a=hypotf(z->x-host->x,z->z-host->z);
        float b=hypotf(z->x-l->remote.x,z->z-l->remote.z);
        if(fminf(a,b)<best) { best=fminf(a,b); selected=b<a; }
    }
    return selected;
}

void lan_host_step(Lan *l,Game *host,World *world,Enemies *e,const LanInput *input,float dt) {
    if(input->actions&LAN_RESET) {
        int waves=e->wave.enabled;
        world_init(world); game_init(host); enemies_init(e,(unsigned)time(NULL));
        game_init(&l->remote); l->remote.x=1.4f;
        l->guest=(LanPlayer){0}; l->guest.health=100; l->guest.grab.owner=-1;
        l->incoming.actions=l->incoming.interact=l->incoming.buy=l->incoming.equip=0;
        l->revive_held=0;
        clear_rescue(l);
        if(waves) wave_start(e);
        return;
    }

    unsigned votes=(input->actions&LAN_VOTE?1u:0u)|(l->ready&&(l->incoming.actions&LAN_VOTE)?2u:0u);
    wave_tick(e,host,l->ready?&l->remote:NULL,votes,dt);
    LanInput local_input=*input, guest_input=l->incoming;
    if(l->auto_fire) guest_input.actions|=LAN_AUTO_FIRE;
    if(l->revive_held) guest_input.actions|=LAN_REVIVE;
    rescue_step(l,host,world,e,&local_input,&guest_input,dt);
    float original[MAX_HOUSES],candidate[MAX_HOUSES];
    for(int j=0;j<world->house_count;j++) original[j]=world->houses[j].door;
    player_step(e,world,host,l->ready&&l->guest.health>0?&l->remote:NULL,&local_input,dt);
    for(int j=0;j<world->house_count;j++) {
        candidate[j]=world->houses[j].door;
        if(l->ready) world->houses[j].door=original[j];
    }
    if(l->ready) {
        LanPlayer local=player_state(e);
        for(int j=0;j<MAX_HOUSES;j++) l->remote.ammo_taken[j]=host->ammo_taken[j];
        use_player(e,l->guest);
        player_step(e,world,&l->remote,local.health>0?host:NULL,&guest_input,dt);
        l->incoming.actions=l->incoming.interact=l->incoming.buy=l->incoming.equip=0;
        l->guest=player_state(e);
        use_player(e,local);
        for(int j=0;j<MAX_HOUSES;j++) host->ammo_taken[j]=l->remote.ammo_taken[j];
        for(int j=0;j<world->house_count;j++) {
            House *h=&world->houses[j];
            if(local.health>0) h->door=candidate[j];
            if(door_blocked(h,h->door,l->remote.x,l->remote.z,PLAYER_RADIUS+.02f) ||
               door_blocked(h,h->door,host->x,host->z,PLAYER_RADIUS+.02f))
                h->door=original[j];
        }
    }
    for(int j=0;j<world->house_count;j++) for(int k=0;k<MAX_ZOMBIES;k++) {
        Zombie *z=&e->zombies[k];
        if(z->state!=Z_UNUSED && z->state!=Z_DEAD &&
           door_blocked(&world->houses[j],world->houses[j].door,z->x,z->z,.35f))
            world->houses[j].door=original[j];
    }
    if(grapple_animating(e)) return;
    if(l->ready && l->guest.grab.state!=GRAB_NONE && l->guest.grab.state!=GRAB_DEAD) return;
    if(guest_target(l,e,host)) {
        LanPlayer local=player_state(e);
        use_player(e,l->guest);
        enemies_update(e,world,&l->remote,dt);
        l->guest=player_state(e);
        use_player(e,local);
    } else enemies_update(e,world,host,dt);
}
