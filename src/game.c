#include "game.h"
#include <math.h>
#include <stddef.h>
static float clampf(float v,float lo,float hi) { return fmaxf(lo,fminf(v,hi)); }
static int circle_box(float x,float z,float radius,float x0,float x1,float z0,float z1) {
    float dx=x-clampf(x,x0,x1),dz=z-clampf(z,z0,z1);
    return dx*dx+dz*dz < radius*radius;
}
/* Porta articulada: transformar jogador para o espaco local da folha. */
int door_blocked(const House *h,float progress,float x,float z,float radius) {
    if(h->open==2) return 0;
    float a=progress*PI/2,dx=x-(h->x-.7f),dz=z-(h->z+h->d/2+.11f);
    float lx=cosf(a)*dx-sinf(a)*dz,lz=sinf(a)*dx+cosf(a)*dz;
    return circle_box(lx,lz,radius,0,1.4f,-.06f,.06f);
}
int world_blocked(const World *w,float x,float z,float radius) {
    if(fabsf(x)+radius>MAP_EDGE || fabsf(z)+radius>MAP_EDGE) return 1;
    for(int i=0;i<w->box_count;i++) {
        const Box *b=&w->boxes[i];
        if(b->solid==BOX_GROUND && b->y-b->sy/2<1.8f && circle_box(x,z,radius,b->x-b->sx/2,b->x+b->sx/2,
                                  b->z-b->sz/2,b->z+b->sz/2)) return 1;
    }
    for(int i=0;i<w->house_count;i++)
        if(door_blocked(&w->houses[i],w->houses[i].door,x,z,radius)) return 1;
    return 0;
}
int world_player_blocked(const World *w,float x,float y,float z,float radius) {
    return stance_blocked(w,x,y,z,radius,0);
}
int stance_blocked(const World *w,float x,float y,float z,float radius,float crouch) {
    if(w->map!=MAP_MANSION && w->map!=MAP_CITY && !crouch) return world_blocked(w,x,z,radius);
    if(fabsf(x)+radius>MAP_EDGE || fabsf(z)+radius>MAP_EDGE) return 1;
    float feet=y-EYE_HEIGHT;
    for(int i=0;i<w->box_count;i++) {
        const Box *b=&w->boxes[i];
        if(!b->solid || b->y-b->sy/2>y+.08f-.66f*crouch) continue;
        float top=b->y+b->sy/2;
        float distance=(b->solid==BOX_PLATFORM || b->solid==BOX_STEP)?.0001f:radius;
        if(top<=feet+(b->solid==BOX_STEP?.27f:.012f)) continue;
        if(circle_box(x,z,distance,b->x-b->sx/2,b->x+b->sx/2,b->z-b->sz/2,b->z+b->sz/2)) return 1;
    }
    for(int i=0;i<w->house_count;i++)
        if(feet<2.4f && door_blocked(&w->houses[i],w->houses[i].door,x,z,radius)) return 1;
    return 0;
}

int world_weapon_allowed(const World *w,int weapon) {
    if(weapon<PISTOL || weapon>=WEAPONS) return 0;
    if(w->map==MAP_CITY || w->map==MAP_MANSION) return weapon==PISTOL || weapon==SHOTGUN;
    if(w->map==MAP_FOREST) return weapon!=SHOTGUN;
    return 1;
}

float world_surface_boxes(const World *w,float x,float z,float max_height,const unsigned short indexes[],int count) {
    float floor=0;
    for(int i=0;i<count;i++) {
        const Box *b=&w->boxes[indexes?indexes[i]:i];
        float top=b->y+b->sy/2;
        if((b->solid==BOX_PLATFORM || b->solid==BOX_STEP) && top<=max_height && top>floor &&
           fabsf(x-b->x)<=b->sx/2+.0001f && fabsf(z-b->z)<=b->sz/2+.0001f) floor=top;
    }
    return floor;
}

float world_surface(const World *w,float x,float z,float max_height) {
    return world_surface_boxes(w,x,z,max_height,NULL,w->box_count);
}

const WeaponSpec weapons[WEAPONS]={
    {"Pistola",0,25,36,12,.23f,1.6f},
    {"Escopeta",250,40,16,6,.85f,2.2f},
    {"M4A4",350,50,60,30,.095f,2.0f},
    {"AWP",600,150,8,1,.90f,2.8f}
};
int game_equip(Game *g,int weapon) {
    if(weapon<0 || weapon>=WEAPONS || !(g->owned&(1<<weapon)) || weapon==g->weapon) return 0;
    g->clips[g->weapon]=g->magazine;
    g->stock[g->weapon]=g->reserve;
    g->weapon=weapon; g->magazine=g->clips[weapon]; g->reserve=g->stock[weapon];
    g->reloading=0; g->reload_left=0; g->flash_left=0;
    return 1;
}
int game_slot(const Game *g,int weapon) {
    for(int j=0;j<WEAPONS;j++) if(g->belt[j]==weapon+1) return j;
    return -1;
}
int game_next(const Game *g,const World *w,int from) {
    for(int j=1;j<=WEAPONS;j++) {
        int slot=(from+j)%WEAPONS,weapon=g->belt[slot]-1;
        if(slot!=from && world_weapon_allowed(w,weapon) && (g->owned&(1<<weapon))) return slot;
    }
    return -1;
}
void game_select(Game *g,const World *w,int slot) {
    if(slot<0 || slot>=WEAPONS) return;
    int weapon=g->belt[slot]-1;
    if(!world_weapon_allowed(w,weapon) || !(g->owned&(1<<weapon))) return;
    g->fists=0; game_equip(g,weapon);
}
void game_melee(Game *g,const World *w) {
    if(g->fists) {
        int at=game_slot(g,g->weapon);
        if(at<0 || !world_weapon_allowed(w,g->weapon)) at=game_next(g,w,-1);
        game_select(g,w,at);
    } else {
        g->fists=1; g->reloading=0; g->reload_left=0;
    }
}
/* Cada comando identifica arma e destino. O host valida posse e faz a troca. */
void game_arrange(Game *g,const World *w,unsigned command) {
    if(!command || command>WEAPONS*(WEAPONS+1)) return;
    int weapon=(command-1)/(WEAPONS+1), dest=(command-1)%(WEAPONS+1);
    if(!(g->owned&(1<<weapon))) return;
    int old=game_slot(g,weapon);
    if(old>=0) g->belt[old]=dest<WEAPONS?g->belt[dest]:0;
    if(dest<WEAPONS) g->belt[dest]=weapon+1;
    if(!g->fists && game_slot(g,g->weapon)<0) {
        int next=game_next(g,w,-1);
        if(next<0) game_melee(g,w);
        else game_select(g,w,next);
    }
}
int game_buy(Game *g,int item) {
    if(item<0 || item>=2*WEAPONS) return 0;
    int weapon=item%WEAPONS, owned=g->owned&(1<<weapon);
    const WeaponSpec *spec=&weapons[weapon];
    if(item<WEAPONS) {
        if(owned || g->wallet<spec->price) return 0;
        g->wallet-=spec->price; g->owned|=1<<weapon;
        g->clips[weapon]=spec->capacity; g->stock[weapon]=spec->pack;
        for(int j=0;j<WEAPONS;j++) {
            int at=(weapon+j)%WEAPONS;
            if(!g->belt[at]) { g->belt[at]=weapon+1; break; }
        }
        g->fists=0; game_equip(g,weapon);
    } else {
        if(!owned || g->wallet<spec->ammo_price) return 0;
        g->wallet-=spec->ammo_price;
        if(g->weapon==weapon) g->reserve+=spec->pack;
        else g->stock[weapon]+=spec->pack;
    }
    return 1;
}
void game_init(Game *g) {
    *g=(Game){0}; g->z=8; g->y=EYE_HEIGHT; g->yaw=-90;
    g->belt[0]=PISTOL+1; g->owned=1<<PISTOL; g->grounded=1; g->magazine=MAGAZINE_SIZE; g->reserve=48;
}
int game_shoot(Game *g) {
    if(g->fists || g->kick_left>KICK_SECONDS-.31f || g->reloading || g->shot_left>0 || g->magazine<=0) return 0;
    --g->magazine; g->shot_left=weapons[g->weapon].cadence; g->flash_left=.09f; return 1;
}
int game_reload(Game *g) {
    if(g->fists) return 0;
    if(g->reloading || g->magazine==weapons[g->weapon].capacity || g->reserve<=0) return 0;
    g->reloading=1; g->reload_left=weapons[g->weapon].reload; return 1;
}
int game_near_door(const Game *g,const World *w) {
    if(g->y-EYE_HEIGHT>1.f) return -1;
    int selected=-1; float best=2.4f*2.4f;
    for(int i=0;i<w->house_count;i++) {
        const House *h=&w->houses[i];
        float dx=g->x-h->x,dz=g->z-(h->z+h->d/2),d=dx*dx+dz*dz;
        if(h->open!=2 && d<best) { best=d; selected=i; }
    }
    return selected;
}
void game_interact(Game *g,World *w) {
    int i=game_near_door(g,w);
    if(i>=0) w->houses[i].open=!w->houses[i].open;
}
void game_move(Game *g,const World *w,float dt,float forward,float side,int jump) {
    float yaw=g->yaw*PI/180,len=sqrtf(forward*forward+side*side);
    if(len>1) { forward/=len; side/=len; }
    g->slide_delay=fmaxf(0,g->slide_delay-dt);
    int moving=len>.1f;
    if(g->grounded && !jump && !g->slide_delay && g->duck && !g->duck_prev &&
       g->sprint && moving && g->run_pose>.30f) {
        float launch=g->hybrid==H_VIRAL?15.f:10.8f;
        g->slide_x=(cosf(yaw)*forward-sinf(yaw)*side)*launch;
        g->slide_z=(sinf(yaw)*forward+cosf(yaw)*side)*launch;
        g->slide=SLIDE_TIME; g->slide_delay=1.05f;
    }
    g->duck_prev=g->duck;
    if(!g->grounded || jump) g->slide=0;
    float next=(g->duck || g->slide>0)?fminf(1,g->crouch+dt*7):fmaxf(0,g->crouch-dt*6);
    if(next>=g->crouch || !stance_blocked(w,g->x,g->y,g->z,PLAYER_RADIUS,next)) g->crouch=next;
    if(g->crouch>.01f) jump=0;
    float speed=g->crouch>.01f?2.35f:g->sprint?(g->hybrid==H_VIRAL?13.f:8.f):5.f;
    /* Corrige interpenetracao antes de mover, inclusive apos reconciliacao LAN. */
    if(w->map==MAP_CITY || w->map==MAP_MANSION) {
        for(int i=0;i<w->box_count;i++) {
            const Box *b=&w->boxes[i];
            if(b->solid!=BOX_STEP || fabsf(g->x-b->x)>b->sx*.5f+.0001f ||
               fabsf(g->z-b->z)>b->sz*.5f+.0001f) continue;
            float top=b->y+b->sy*.5f+EYE_HEIGHT;
            if(g->y<top-.001f) { g->y=top; g->grounded=1; g->vy=0; }
        }
    }
    float dx=(cosf(yaw)*forward-sinf(yaw)*side)*speed*dt;
    float dz=(sinf(yaw)*forward+cosf(yaw)*side)*speed*dt;
    if(g->slide>0) {
        float drag=.2f+.8f*g->slide/SLIDE_TIME;
        dx=g->slide_x*dt*drag; dz=g->slide_z*dt*drag;
        g->slide=fmaxf(0,g->slide-dt);
    }
    float previous_x=g->x,previous_z=g->z;
    /* Eixos independentes permitem deslizar junto as paredes. */
    if(!stance_blocked(w,g->x+dx,g->y,g->z,PLAYER_RADIUS,g->crouch)) g->x+=dx;
    if(!stance_blocked(w,g->x,g->y,g->z+dz,PLAYER_RADIUS,g->crouch)) g->z+=dz;
    float travel=hypotf(g->x-previous_x,g->z-previous_z);
    if(g->slide>0 && travel<dt*.5f) g->slide=0;
    int fast=g->sprint && !g->crouch && travel>6.f*dt;
    g->run_pose+=((fast && g->grounded)-g->run_pose)*fminf(1,dt*11);
    if(g->grounded) g->running_jump=jump && fast;
    if(g->kick_pending && g->running_jump) g->flying_kick=1;
    float intensity=g->grounded?clampf(travel/(5*fmaxf(dt,.0001f)),0,1):0;
    g->motion+=(intensity-g->motion)*fminf(1,dt*14);
    if(g->grounded && !g->slide) g->bob+=travel*(g->frenzy?3.05f:1.9f);
    if(jump && g->grounded) { g->vy=g->hybrid==H_VIRAL?8:5; g->grounded=0; }
    float previous=g->y;
    g->vy-=15*dt; g->y+=g->vy*dt;
    if(w->map==MAP_MANSION || w->map==MAP_CITY) {
        if(g->vy>0 && stance_blocked(w,g->x,g->y,g->z,PLAYER_RADIUS,g->crouch)) {
            g->y=previous; g->vy=0;
        }
        float floor=world_surface(w,g->x,g->z,previous-EYE_HEIGHT+(g->grounded?.27f:.01f));
        if(g->grounded && previous-EYE_HEIGHT-floor<=.27f) g->y=floor+EYE_HEIGHT;
        if(g->y<=floor+EYE_HEIGHT) { g->y=floor+EYE_HEIGHT; g->vy=0; g->grounded=1; }
        else g->grounded=0;
        return;
    }
    /* Teto e verga: salto nao atravessa cobertura nem o topo da porta. */
    for(int i=0;i<w->house_count;i++) {
        const House *h=&w->houses[i]; float ceiling=100;
        if(w->roofs&(1u<<i)) continue;
        if(fabsf(g->x-h->x)<h->w/2+.3f && fabsf(g->z-h->z)<h->d/2+.3f) ceiling=2.85f;
        if(fabsf(g->x-h->x)<1.0f && fabsf(g->z-(h->z+h->d/2))<.45f) ceiling=2.3f;
        if(g->y>ceiling) { g->y=ceiling; if(g->vy>0) g->vy=0; }
    }
    if(g->y<=EYE_HEIGHT) { g->y=EYE_HEIGHT; g->vy=0; g->grounded=1; }
}
void game_update(Game *g,World *w,float dt,float forward,float side,int jump) {
    /* Quem chama usa passos fixos de 1/120s; limitacao protege chamadas externas. */
    dt=clampf(dt,0,.02f);
    g->kick_left=fmaxf(0,g->kick_left-dt);
    g->shot_left=fmaxf(0,g->shot_left-dt); g->flash_left=fmaxf(0,g->flash_left-dt);
    if(g->reloading) {
        g->reload_left-=dt;
        if(g->reload_left<=0) {
            int n=weapons[g->weapon].capacity-g->magazine; if(n>g->reserve) n=g->reserve;
            g->magazine+=n; g->reserve-=n; g->reloading=0; g->reload_left=0;
        }
    }
    for(int i=0;i<w->house_count;i++) {
        House *h=&w->houses[i]; if(h->open==2) continue; float next=clampf(h->door+(h->open?1:-1)*1.6f*dt,0,1);
        /* Bloqueia a animacao quando a folha encontraria o jogador. */
        if(!door_blocked(h,next,g->x,g->z,PLAYER_RADIUS+.02f)) h->door=next;
    }
    game_move(g,w,dt,forward,side,jump);
    g->chimney=fminf(1,g->chimney+dt*.65f);
    /* Uma caixa de 24 balas em cada casa, coletada por proximidade. */
    for(int i=0;i<w->house_count;i++) {
        House *h=&w->houses[i]; float dx2=g->x-h->x,dz2=g->z-(h->z-1.1f);
        if(!g->ammo_taken[i] && g->y<EYE_HEIGHT+.5f && dx2*dx2+dz2*dz2<.75f*.75f) {
            g->ammo_taken[i]=1;
            if(g->weapon==PISTOL) g->reserve+=24; else g->stock[PISTOL]+=24;
        }
    }
}
