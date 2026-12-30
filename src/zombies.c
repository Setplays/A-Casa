#include "zombies.h"
#include "grapple.h"
#include <math.h>
#include <string.h>
#include <float.h>
#include <stdlib.h>
static float clampf(float v,float a,float b) { return fmaxf(a,fminf(b,v)); }
static float rand01(Enemies *e) {
    e->random_state=1664525u*e->random_state+1013904223u;
    return (e->random_state>>8)/16777216.0f;
}
static int cell(float x,float z) {
    int ix=(int)floorf((x+MAP_EDGE)/NAV_STEP+.5f);
    int iz=(int)floorf((z+MAP_EDGE)/NAV_STEP+.5f);
    if(ix<0||iz<0||ix>=NAV_SIZE||iz>=NAV_SIZE) return -1;
    return iz*NAV_SIZE+ix;
}
static float cell_x(int n) { return (n%NAV_SIZE)*NAV_STEP-MAP_EDGE; }
static float cell_z(int n) { return (n/NAV_SIZE)*NAV_STEP-MAP_EDGE; }
static int neighbor(int n,int d) {
    int x=n%NAV_SIZE,z=n/NAV_SIZE;
    if(d==0) x--;
    if(d==1) x++;
    if(d==2) z--;
    if(d==3) z++;
    if(x<0||z<0||x>=NAV_SIZE||z>=NAV_SIZE) return -1;
    return z*NAV_SIZE+x;
}
void enemies_init(Enemies *e,unsigned seed) {
    memset(e,0,sizeof *e); e->random_state=seed?seed:1; e->health=100; e->grab.owner=-1;
    for(int i=0;i<NAV_CELLS;i++) e->distance[i]=-1;
}
void enemies_toggle(Enemies *e) {
    if(e->health<=0 || e->wave.enabled) return;
    e->spawning=!e->spawning; if(e->spawning) e->spawn_left=.4f;
    e->nav_left=0;
}
int enemies_alive(const Enemies *e) {
    int n=0; for(int i=0;i<MAX_ZOMBIES;i++)
        if(e->zombies[i].state!=Z_UNUSED && e->zombies[i].state!=Z_DEAD) n++;
    return n;
}
void wave_start(Enemies *e) {
    e->wave=(Wave){.enabled=1,.number=1,.pending=6,.players=1};
    e->spawn_left=.5f; e->spawning=1;
}
int wave_highlight(const Enemies *e) {
    const Wave *wave=&e->wave;
    return wave->enabled && wave->rest<=0 && e->campaign.phase==ROUTE_PLAY &&
        (wave->elapsed>=60 || enemies_alive(e)+wave->pending<=3);
}
void wave_tick(Enemies *e,const World *world,Game *const players[],int slots,unsigned votes,float dt) {
    Wave *w=&e->wave;
    int count=0;
    unsigned mask=0;
    e->has_infected=0;
    for(int i=0;i<slots;i++) if(players[i]) {
        mask|=1u<<i;
        count++;
        e->has_infected|=players[i]->infected;
    }
    if(!w->enabled || !count) return;
    w->players=count;
    Campaign *c=&e->campaign;
    if(c->phase!=ROUTE_PLAY) return;
    if(w->rest<=0) w->elapsed+=dt;
    else w->elapsed=0;
    if(w->rest>0) {
        int checkpoint=w->number%5==0;
        int objective=world->map==MAP_CITY?(c->food>=15 && c->water>=10):
                      world->map==MAP_FOREST?c->hunted>=5:1;
        if(checkpoint && objective) {
            c->phase=ROUTE_VOTE; c->clock=30;
            c->route_votes[0]=c->route_votes[1]=0;
            return;
        }
        w->votes=checkpoint?0:(int)(((unsigned)w->votes|votes)&mask);
        w->rest=fmaxf(0,w->rest-dt);
        if(!checkpoint && (unsigned)w->votes==mask) w->rest=0;
        if(w->rest==0) {
            if(checkpoint) { c->phase=ROUTE_FAILED; e->spawning=0; return; }
            if(!w->entry) {
                if(w->number<1000000) w->number++;
                w->pending=6+3*(w->number-1)+3*(count-1);
            }
            w->entry=0;
            w->votes=0; e->spawn_left=.5f; e->spawning=1;
        }
    } else if(w->pending==0 && enemies_alive(e)==0) {
        e->spawning=0; w->rest=WAVE_BREAK; w->votes=0;
        for(int i=0;i<slots;i++) if(players[i]) {
            players[i]->wallet+=100;
            memset(players[i]->ammo_taken,0,sizeof players[i]->ammo_taken);
        }
    }
}

MapId campaign_vote(Enemies *e,const unsigned choices[],unsigned mask,float dt) {
    Campaign *c=&e->campaign;
    if(c->phase!=ROUTE_VOTE) return MAP_HOME;
    int totals[2]={0};
    for(int option=0;option<2;option++) c->route_votes[option]&=mask;
    for(int i=0;i<PARTY_SIZE;i++) if(mask&(1u<<i)) {
        if(choices[i]==1 || choices[i]==2) {
            c->route_votes[0]&=~(1u<<i); c->route_votes[1]&=~(1u<<i);
            c->route_votes[choices[i]-1]|=1u<<i;
        }
        for(int option=0;option<2;option++)
            if(c->route_votes[option]&(1u<<i)) totals[option]++;
    }
    c->clock=fmaxf(0,c->clock-dt);
    if(c->clock>0 && (c->route_votes[0]|c->route_votes[1])!=mask) return MAP_HOME;
    int second=totals[1]>totals[0] || (totals[0]==totals[1] && (c->route_votes[1]&1));
    return e->wave.number%10==5?(second?MAP_FOREST:MAP_CITY):(second?MAP_BASE:MAP_MANSION);
}

const float trap_sites[TRAP_COUNT][2]={{0,8.1f},{0,5.1f},{-3.1f,.5f}};
const int trap_prices[TRAP_COUNT]={100,75,125};
const char *const trap_names[TRAP_COUNT]={"Escopeta de fio","Armadilha de urso","Machados de queda"};

int campaign_buy_trap(Enemies *e,Game *g,const World *world,int trap) {
    if(world->map!=MAP_MANSION || trap<0 || trap>=TRAP_COUNT || e->wave.rest<=0 ||
       e->campaign.phase!=ROUTE_PLAY || e->campaign.traps[trap] || g->wallet<trap_prices[trap]) return 0;
    g->wallet-=trap_prices[trap];
    e->campaign.traps[trap]=1;
    return 1;
}

void loot_collect(Enemies *e,Game *g) {
    for(int i=0;i<MAX_LOOT;i++) {
        Loot *drop=&e->loot[i];
        if(!(drop->cash||drop->vaccine||drop->ammo) || (hypotf(drop->x-g->x,drop->z-g->z)>.85f ||
           fabsf(drop->height-(g->y-EYE_HEIGHT))>.7f)) continue;
        g->wallet+=drop->cash; drop->cash=0;
        if(g->weapon==PISTOL) g->reserve+=drop->ammo;
        else g->stock[PISTOL]+=drop->ammo;
        drop->ammo=0;
        if(g->infected && drop->vaccine) {
            g->infected=g->episodes=g->frenzy=g->taps=0; g->infection_clock=g->frenzy_age=0; drop->vaccine=0;
        }
    }
}
static int clear_segment(const World *,float,float,float,float,float);
static void choose_direction(Enemies *,const World *,const Game *,Zombie *);
int infection_warning(const Game *g) {
    return g->infected && !g->frenzy && g->infection_clock<=INFECTION_WARNING_SECONDS;
}

float infection_warning_pose(const Game *g) {
    float t=clampf((INFECTION_WARNING_SECONDS-g->infection_clock)/.48f,0,1);
    return t*t*(3-2*t);
}

int infection_tick(Enemies *e,Game *g,Game *other,World *world,unsigned taps,float dt) {
    if(!g->infected) return 0;
    if(!g->frenzy) {
        g->infection_clock=fmaxf(0,g->infection_clock-dt);
        if(g->infection_clock>0) {
            if(!infection_warning(g)) return 0;
            g->reloading=0; g->reload_left=g->flash_left=0;
            game_update(g,world,dt,0,0,0);
            return 1;
        }
        g->frenzy=1; g->taps=0; g->frenzy_age=0; g->pitch=0;
        g->reloading=0; g->reload_left=g->flash_left=0;
        if(g->episodes<1000000) g->episodes++;
    }
    int threshold=6+3*g->episodes;
    if(taps>(unsigned)(threshold-g->taps)) taps=(unsigned)(threshold-g->taps);
    g->taps+=(int)taps;
    if(g->taps>=threshold) {
        g->frenzy=0; g->infection_clock=27; g->taps=0; g->frenzy_age=0;
        return 0;
    }
    g->frenzy_age+=dt;
    float movement=0;
    if(other) {
        float dx=other->x-g->x,dz=other->z-g->z,dist=hypotf(dx,dz);
        if(dist<=12 && clear_segment(world,g->x,g->z,other->x,other->z,PLAYER_RADIUS)) {
            if(dist>.85f) movement=VIRAL_RUN_SPEED/5.0f;
            if(dist>.01f) g->yaw=atan2f(dz,dx)*180/PI;
            g->infection_clock=0;
        } else {
            g->infection_clock=fmaxf(0,g->infection_clock-dt);
            if(g->infection_clock==0) {
                enemies_rebuild_nav(e,world,other);
                Zombie walker={.x=g->x,.z=g->z};
                choose_direction(e,world,other,&walker);
                if(hypotf(walker.dir_x,walker.dir_z)>.001f) {
                    g->yaw=atan2f(walker.dir_z,walker.dir_x)*180/PI;
                    g->infection_clock=.45f;
                } else g->infection_clock=.12f;
                e->nav_left=0;
            }
            if(g->infection_clock>.12f) movement=VIRAL_RUN_SPEED/5.0f;
        }
    }
    game_update(g,world,dt,movement,0,0);
    return 1;
}
float zombie_size(const Zombie *z) { return z->kind==MUSCLE?1.38f:z->kind==VIRAL?.9f:1; }
void enemies_rebuild_nav(Enemies *e,const World *w,const Game *g) {
    /* Campo de distancias compartilhado: um BFS para todos os inimigos.
       Reconsulta portas a cada 0.5 s; arestas tambem precisam estar livres. */
    Game goal=*g;
    if(w->map==MAP_MANSION) {
        int up=g->y-EYE_HEIGHT>1.45f;
        if(up) { goal.x=0; goal.z=-1.5f; }
        if(w->houses[0].open!=2 && w->houses[0].door<.78f && fabsf(g->x)<9 && fabsf(g->z)<7) {
            goal.x=0; goal.z=8;
        }
        /* Campo superior separado. Apenas o patamar norte liga os andares. */
        int start=-1,head=0,tail=0;
        float best=FLT_MAX;
        for(int i=0;i<41*33;i++) {
            float x=(i%41-20)*.5f,z=(i/41-16)*.5f;
            e->upstairs[i]=-2;
            if(world_surface(w,x,z,3.01f)<2.95f || world_player_blocked(w,x,4.7f,z,.35f)) continue;
            e->upstairs[i]=-1;
            float d=hypotf(x-(up?g->x:0),z-(up?g->z:-6.f));
            if(d<best) { best=d; start=i; }
        }
        if(start>=0) { e->upstairs[start]=0; e->queue[tail++]=start; }
        while(head<tail) {
            int n=e->queue[head++];
            for(int j=0;j<4;j++) {
                int v=n+(int[]){1,-1,41,-41}[j];
                if(v<0 || v>=41*33 || e->upstairs[v]!=-1) continue;
                e->upstairs[v]=e->upstairs[n]+1;
                e->queue[tail++]=v;
            }
        }
        g=&goal;
    }
    int dirty=!e->nav_valid || w->damage_id!=e->nav_damage;
    e->nav_damage=w->damage_id;
    for(int i=0;i<w->house_count;i++)
        if(fabsf(e->nav_doors[i]-w->houses[i].door)>.001f) dirty=1;
    if(dirty) {
        enum { GRID=2*NAV_SIZE-1 };
        unsigned char blocked[GRID][GRID]={{0}};
        for(int i=0;i<w->box_count;i++) {
            const Box *p=&w->boxes[i];
            if(p->solid!=BOX_GROUND || p->y-p->sy*.5f>=1.8f) continue;
            int x0=(int)fmaxf(0,(MAP_EDGE+p->x-p->sx*.5f-.35f)*4);
            int x1=(int)fminf(GRID-1,(MAP_EDGE+p->x+p->sx*.5f+.35f)*4);
            int z0=(int)fmaxf(0,(MAP_EDGE+p->z-p->sz*.5f-.35f)*4);
            int z1=(int)fminf(GRID-1,(MAP_EDGE+p->z+p->sz*.5f+.35f)*4);
            for(int z=z0;z<=z1;z++) for(int x=x0;x<=x1;x++) {
                float dx=fmaxf(0,fabsf(x*.25f-MAP_EDGE-p->x)-p->sx*.5f);
                float dz=fmaxf(0,fabsf(z*.25f-MAP_EDGE-p->z)-p->sz*.5f);
                if(dx*dx+dz*dz<.34f*.34f) blocked[z][x]=1;
            }
        }
        for(int i=0;i<w->house_count;i++) {
            const House *h=&w->houses[i];
            int cx=(int)((h->x+MAP_EDGE)*4),cz=(int)((h->z+h->d*.5f+MAP_EDGE)*4);
            for(int z=cz-9;z<=cz+4;z++) for(int x=cx-6;x<=cx+6;x++)
                if(z>=0 && x>=0 && z<GRID && x<GRID && door_blocked(h,h->door,x*.25f-MAP_EDGE,z*.25f-MAP_EDGE,.34f))
                    blocked[z][x]=1;
        }
        for(int n=0;n<NAV_CELLS;n++) {
            int x=(n%NAV_SIZE)*2,z=(n/NAV_SIZE)*2;
            e->blocked[n]=x<2 || z<2 || x>=GRID-2 || z>=GRID-2 || blocked[z][x];
            e->edges[n]=0;
        }
        for(int n=0;n<NAV_CELLS;n++) if(!e->blocked[n]) {
            int x=(n%NAV_SIZE)*2,z=(n/NAV_SIZE)*2;
            for(int d=1;d<=3;d+=2) {
                int v=neighbor(n,d);
                if(v<0 || e->blocked[v] || blocked[z+(d==3)][x+(d==1)]) continue;
                e->edges[n]|=(unsigned char)(1u<<d);
                e->edges[v]|=(unsigned char)(1u<<(d-1));
            }
        }
        for(int i=0;i<w->house_count;i++) e->nav_doors[i]=w->houses[i].door;
        e->nav_valid=1;
    }
    for(int i=0;i<NAV_CELLS;i++) e->distance[i]=-1;
    int start=cell(g->x,g->z);
    if(start<0 || e->blocked[start]) {
        float best=4; start=-1;
        for(int i=0;i<NAV_CELLS;i++) if(!e->blocked[i]) {
            float dx=cell_x(i)-g->x,dz=cell_z(i)-g->z,d=dx*dx+dz*dz;
            if(d<best) { best=d; start=i; }
        }
    }
    if(start<0) return;
    int head=0,tail=0; e->queue[tail++]=start; e->distance[start]=0;
    while(head<tail) {
        int n=e->queue[head++];
        for(int d=0;d<4;d++) {
            int v=neighbor(n,d);
            if(v<0 || !(e->edges[n]&(1u<<d)) || e->distance[v]>=0) continue;
            e->distance[v]=e->distance[n]+1; e->queue[tail++]=v;
        }
    }
}
static int outside_houses(const World *w,float x,float z) {
    for(int i=0;i<w->house_count;i++) {
        const House *h=&w->houses[i];
        if(fabsf(x-h->x)<h->w/2+.8f && fabsf(z-h->z)<h->d/2+.8f) return 0;
    }
    return 1;
}
int enemies_spawn_at(Enemies *e,const World *w,const Game *g,float x,float z) {
    float dx=x-g->x,dz=z-g->z;
    int n=cell(x,z);
    if(dx*dx+dz*dz<8*8 || n<0 || e->distance[n]<0 ||
       world_blocked(w,x,z,.65f) || !outside_houses(w,x,z)) return 0;
    for(int i=0;i<MAX_ZOMBIES;i++) {
        Zombie *a=&e->zombies[i];
        if(a->state==Z_UNUSED||a->state==Z_DEAD) continue;
        dx=a->x-x; dz=a->z-z; if(dx*dx+dz*dz<2.25f) return 0;
    }
    for(int i=0;i<MAX_ZOMBIES;i++) if(e->zombies[i].state==Z_UNUSED) {
        e->zombies[i]=(Zombie){0}; Zombie *a=&e->zombies[i];
        a->x=x; a->z=z; a->yaw=atan2f(g->x-x,g->z-z)*180/PI;
        a->state=Z_RISING; a->phase=rand01(e)*6.28f;
        if(w->map==MAP_BASE) a->kind=VIRAL+(int)(rand01(e)*4);
        else if(e->wave.enabled) {
            float chance=fminf(.80f,.08f*(e->wave.number-1));
            if(rand01(e)<chance) a->kind=VIRAL+(int)(rand01(e)*4);
        }
        return 1;
    }
    return 0;
}
float zombie_height(const Zombie *z) {
    float progress=z->leap>0?clampf(1-z->leap/VIRAL_LEAP_TIME,0,1):0;
    return z->elevation+sinf(progress*PI)*.87f;
}

ZombiePose zombie_pose(const Zombie *z) {
    ZombiePose p={1,0};
    if(z->state==Z_RISING) {
        float t=clampf(z->age/EMERGE_SECONDS,0,1);
        float s=t*t*(3-2*t); p.y=1-2.05f*(1-s);
    } else if(z->state==Z_FALLING) {
        float t=clampf(z->age/FALL_SECONDS,0,1),s=t*t*(3-2*t);
        p.lean=s*90; p.y=1-.62f*s;
    } else if(z->state==Z_CRAWLING) { p.lean=90; p.y=.38f; }
    else if(z->state==Z_DEAD) {
        float t=clampf(z->age/FALL_SECONDS,0,1);
        t=t*t*(3-2*t);
        p.lean=z->death_lean+(90-z->death_lean)*t;
        p.y=z->death_y+(.38f-z->death_y)*t-fmaxf(0,z->age-4.5f)*.6f;
    }
    if(z->state==Z_STUNNED && z->crippled) { p.lean=90; p.y=.38f; }
    if(z->grab_pose>0) {
        float t=z->grab_pose;
        float target_y=z->crippled?.94f:1.0f;
        float target_lean=z->crippled?25:0;
        p.y=p.y*(1-t)+target_y*t; p.lean=p.lean*(1-t)+target_lean*t;
    }
    if(z->state==Z_WALKING && !z->held && z->stun<=0) {
        p.y+=fabsf(sinf(z->phase))*(z->kind==VIRAL?.065f:.033f);
        if(z->kind==VIRAL) p.lean+=z->legs?6:11;
        if(z->kind==MUSCLE) p.lean+=3;
    }
    if(z->leap>0) p.lean=25;
    if(z->climbing) { p.lean=-6; p.y=1; }
    if(z->mounted) {
        p.y+=(.65f-p.y)*z->grab_pose;
        p.lean=30*z->grab_pose+z->bite_pose*27;
    }
    p.lean-=z->knock_pose*18;
    if(z->stun>0) { p.y-=.22f; p.lean+=12; }
    return p;
}
int zombie_parts(const Zombie *z,ZombiePart out[10]) {
    float gait=z->state==Z_WALKING && !z->held && !z->stun?sinf(z->phase):0;
    float stride=z->kind==VIRAL?(z->legs?.18f:.29f):z->kind==MUSCLE?.10f:.16f;
    float swing=gait*stride;
    float dig=z->state==Z_RISING?sinf(z->age*12)*.17f:0;
    float crawl=z->state==Z_CRAWLING?sinf(z->phase)*.12f:0;
    /* Pivo da pose na cintura (Y=1). Frente local = +Z. */
    out[0]=(ZombiePart){0,1.78f,.02f,.42f,.42f,.40f,HIT_HEAD,1,0};
    out[1]=(ZombiePart){0,1.3f,0,.60f,.65f,.34f,HIT_BODY,0,0};
    out[2]=(ZombiePart){0,.90f,0,.50f,.22f,.33f,HIT_BODY,0,0};
    out[3]=(ZombiePart){-.16f,.42f,swing,.20f,.76f,.24f,HIT_LEG,0,0};
    out[4]=(ZombiePart){.16f,.42f,-swing,.20f,.76f,.24f,z->kind==VIRAL?HIT_OTHER_LEG:HIT_LEG,0,0};
    out[5]=(ZombiePart){-.40f,1.27f+dig,.17f+crawl,.20f,.48f,.23f,HIT_BODY,0,0};
    out[6]=(ZombiePart){.40f,1.27f-dig,.17f-crawl,.20f,.48f,.23f,HIT_BODY,0,0};
    out[7]=(ZombiePart){-.40f,1.12f+dig,.42f+crawl,.18f,.18f,.45f,HIT_BODY,1,0};
    out[8]=(ZombiePart){.40f,1.12f-dig,.42f-crawl,.18f,.18f,.45f,HIT_BODY,1,0};
    for(int side=0;side<2;side++) {
        float sign=side?1.f:-1.f;
        float step=gait*sign;
        out[3+side].angle=step*(z->kind==VIRAL?37:24);
        out[3+side].y+=fmaxf(0,step)*.07f;
        out[5+side].angle=-step*24;
        out[7+side].angle=-step*27;
        out[7+side].z-=step*.09f;
        if(z->state==Z_CRAWLING) {
            float reach=sinf(z->phase+side*PI);
            out[5+side].angle=reach*30;
            out[7+side].angle=reach*19;
            out[7+side].y+=reach*.09f;
            out[3+side].angle=reach*13;
        }
    }
    if(z->state==Z_RISING) {
        /* Bracos erguidos: maos rompem a terra antes do corpo terminar de sair. */
        out[5].y=1.60f+dig; out[6].y=1.60f-dig;
        out[7].y=1.90f+dig; out[8].y=1.90f-dig;
        out[7].sy=out[8].sy=.24f;
        out[5].angle=dig*120; out[6].angle=-dig*120;
        out[7].angle=dig*95; out[8].angle=-dig*95;
    }
    if(z->grab_pose>0) {
        float t=z->grab_pose;
        for(int k=5;k<=8;k++) {
            out[k].angle*=1-t;
            out[k].x=out[k].x*(1-t)+(k%2?-.34f:.34f)*t;
            out[k].y=out[k].y*(1-t)+1.43f*t;
            out[k].z=out[k].z*(1-t)+(k<7?.26f:.61f)*t;
        }
    }
    if(z->kind==MUSCLE) {
        out[1].sx=.78f; out[1].sz=.47f;
        for(int i=5;i<=8;i++) { out[i].sx*=1.35f; out[i].x*=1.25f; }
    }
    if(z->stun>0) {
        for(int i=5;i<=8;i++) {
            out[i].x=i%2?-.27f:.27f;
            out[i].y=i<7?1.62f:1.81f; out[i].z=.20f;
        }
    }
    if(z->climbing || z->mounted || z->leap>0) {
        for(int side=0;side<2;side++) {
            float swing=sinf(z->phase+side*PI);
            if(z->climbing) {
                out[5+side].y=1.52f+swing*.19f; out[5+side].angle=42+swing*18;
                out[7+side].y=1.80f+swing*.27f; out[7+side].z=.28f;
                out[3+side].y=.55f-swing*.17f; out[3+side].angle=-22+swing*21;
            } else if(z->mounted) {
                out[3+side].x=(side?1.f:-1.f)*.28f;
                out[3+side].y=.64f; out[3+side].angle=-62;
                out[7+side].y=1.16f; out[7+side].z=.58f; out[7+side].angle=35;
            } else {
                out[3+side].angle=-36; out[3+side].y=.57f;
                out[7+side].y=1.55f; out[7+side].z=.64f;
            }
        }
    }
    out[0].z+=z->bite_pose*.22f; out[0].y-=z->bite_pose*.06f;
    return 9;
}
/* Ray/AABB por slabs: direction pode ter componentes nulas. */
static float ray_box(const float o[3],const float d[3],const float lo[3],const float hi[3]) {
    float enter=0,leave=1000;
    for(int k=0;k<3;k++) {
        if(fabsf(d[k])<1e-7f) { if(o[k]<lo[k]||o[k]>hi[k]) return FLT_MAX; }
        else {
            float a=(lo[k]-o[k])/d[k],b=(hi[k]-o[k])/d[k];
            if(a>b) { float t=a; a=b; b=t; }
            enter=fmaxf(enter,a); leave=fminf(leave,b);
            if(enter>leave) return FLT_MAX;
        }
    }
    return enter;
}
static void inverse_yaw(float v[3],float degrees) {
    float a=degrees*PI/180,x=v[0],z=v[2];
    v[0]=cosf(a)*x-sinf(a)*z; v[2]=sinf(a)*x+cosf(a)*z;
}
/* As pernas visuais continuam inteiras na locomocao. Durante a queda,
   cada perna tem uma coxa e uma canela articuladas no joelho. */
static const int rag_parent[RAGDOLL_PARTS]={1,2,-1,2,2,1,1,5,6,3,4};
static const float rag_mass[RAGDOLL_PARTS]={4,22,12,7,7,3,3,2,2,4,4};
static const float rag_radius[RAGDOLL_PARTS]={.20f,.23f,.16f,.10f,.10f,.11f,.11f,.085f,.085f,.10f,.10f};

int zombie_rag_piece(int index) {
    return index>=ZOMBIE_PARTS?index-6:index;
}

static unsigned rag_expand(unsigned bits) {
    return bits|((bits&((1u<<3)|(1u<<4)))<<6);
}

unsigned zombie_rag_mask(const Zombie *z) {
    return z->ragdoll?(1u<<RAGDOLL_PARTS)-1:rag_expand(z->detached);
}

static int rag_detached(const Zombie *z,int index) {
    return (z->detached&(1u<<zombie_rag_piece(index)))!=0;
}

static int rag_leg(int index) {
    return index==3 || index==4 || index>=ZOMBIE_PARTS;
}

static void rag_half_leg(int index,ZombiePart *part) {
    if(!rag_leg(index)) return;
    float offset=part->sy*(index>=ZOMBIE_PARTS?-.25f:.25f);
    float angle=part->angle*PI/180;
    part->y+=offset*cosf(angle);
    part->z+=offset*sinf(angle);
    part->sy*=.5f;
}

static void part_axes(float yaw,float lean,float angle,float axes[3][3]) {
    yaw*=PI/180; float pitch=(lean+angle)*PI/180;
    float c=cosf(yaw),s=sinf(yaw),p=cosf(pitch),q=sinf(pitch);
    memcpy(axes,(float[3][3]){{c,0,-s},{s*q,p,c*q},{s*p,-q,c*p}},sizeof(float[3][3]));
}

void zombie_part_frame(const Zombie *z,const ZombiePart *part,float point[3],float axes[3][3]) {
    ZombiePose pose=zombie_pose(z);
    float root[3][3],scale=zombie_size(z);
    part_axes(z->yaw,pose.lean,0,root);
    float offset[]={part->x,part->y-1,part->z};
    float origin[]={z->x,zombie_height(z)+pose.y*scale,z->z};
    for(int k=0;k<3;k++)
        point[k]=origin[k]+scale*(root[0][k]*offset[0]+root[1][k]*offset[1]+root[2][k]*offset[2]);
    part_axes(z->yaw,pose.lean,part->angle,axes);
}

static float length3(const float v[3]) {
    return sqrtf(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);
}

static float dot3(const float a[3],const float b[3]) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

static void cross3(const float a[3],const float b[3],float out[3]) {
    out[0]=a[1]*b[2]-a[2]*b[1];
    out[1]=a[2]*b[0]-a[0]*b[2];
    out[2]=a[0]*b[1]-a[1]*b[0];
}

static float unit3(float v[3]) {
    float length=length3(v);
    if(length>.0001f) for(int k=0;k<3;k++) v[k]/=length;
    return length;
}

/* Transporta o referencial original pelo giro minimo da articulacao. Um
   impulso altera apenas a velocidade, portanto a primeira pose e identica. */
static void transport_axes(const float rest[3],const float current[3],float axes[3][3]) {
    float cross[3]; cross3(rest,current,cross);
    float cosine=dot3(rest,current);
    if(cosine<-.999f) {
        const float other[]={fabsf(rest[0])<.8f?1.f:0.f,fabsf(rest[0])<.8f?0.f:1.f,0};
        cross3(rest,other,cross); unit3(cross);
        for(int i=0;i<3;i++) {
            float projection=2*dot3(cross,axes[i]);
            for(int k=0;k<3;k++) axes[i][k]=projection*cross[k]-axes[i][k];
        }
        return;
    }
    for(int i=0;i<3;i++) {
        float linear[3],quadratic[3];
        cross3(cross,axes[i],linear); cross3(cross,linear,quadratic);
        for(int k=0;k<3;k++) axes[i][k]+=linear[k]+quadratic[k]/(1+cosine);
    }
}

static void rag_joint_direction(const Zombie *z,int index,float direction[3]) {
    /* As canelas acompanham o joelho e as coxas acompanham o quadril.
       A pelve acompanha a coluna inferior mesmo com uma perna separada. */
    int parent=index==2?1:rag_parent[index];
    if(rag_detached(z,index) && !rag_detached(z,parent)) {
        memset(direction,0,3*sizeof(float));
        return;
    }
    const float *part=z->rag_points[index].pos,*joint=z->rag_points[parent].pos;
    for(int k=0;k<3;k++) direction[k]=part[k]-joint[k];
    unit3(direction);
}

static void rag_carry(const Zombie *z,const float from[3],float to[3]) {
    const float (*rest)[3]=z->rag_points[1].basis;
    const float (*current)[3]=z->rag_frame;
    float x=dot3(rest[0],from),y=dot3(rest[1],from),zz=dot3(rest[2],from);
    for(int k=0;k<3;k++) to[k]=x*current[0][k]+y*current[1][k]+zz*current[2][k];
}

void zombie_rag_box(const Zombie *z,int index,ZombiePart *part,float axes[3][3]) {
    const RagdollPoint *p=&z->rag_points[index];
    part->x=p->pos[0]; part->y=p->pos[1]; part->z=p->pos[2]; part->sy=p->sy;
    if(rag_detached(z,index)) {
        int leg_pair=rag_leg(index);
        int root=leg_pair?zombie_rag_piece(index):index;
        const RagdollPoint *rotation=&z->rag_points[root];
        if(leg_pair) {
            const float *upper=z->rag_points[root].pos,*lower=z->rag_points[root+6].pos;
            float joint[]={upper[0]-lower[0],upper[1]-lower[1],upper[2]-lower[2]};
            memcpy(axes,p->basis,sizeof p->basis);
            if(unit3(joint)>.0001f) transport_axes(rotation->basis[1],joint,axes);
        } else {
            float angle=p->spin*PI/180,c=cosf(angle),s=sinf(angle);
            for(int k=0;k<3;k++) {
                axes[0][k]=p->basis[0][k];
                axes[1][k]=p->basis[1][k]*c+p->basis[2][k]*s;
                axes[2][k]=p->basis[2][k]*c-p->basis[1][k]*s;
            }
        }
        return;
    }
    float transported[3],joint[3];
    for(int k=0;k<3;k++) rag_carry(z,p->basis[k],axes[k]);
    if(index>=ZOMBIE_PARTS) {
        int thigh=index-6;
        ZombiePart upper={0};
        float thigh_axes[3][3];
        zombie_rag_box(z,thigh,&upper,thigh_axes);
        float half=upper.sy*zombie_size(z)*.5f;
        for(int k=0;k<3;k++) {
            transported[k]=-axes[1][k];
            joint[k]=p->pos[k]-z->rag_points[thigh].pos[k]+half*thigh_axes[1][k];
        }
        unit3(joint);
    } else if(index==7 || index==8) {
        int parent=rag_parent[index];
        ZombiePart upper={0};
        float upper_axes[3][3];
        zombie_rag_box(z,parent,&upper,upper_axes);
        rag_carry(z,p->joint,transported);
        float arm=upper.sy*zombie_size(z)*.46f;
        for(int k=0;k<3;k++) joint[k]=p->pos[k]-z->rag_points[parent].pos[k]+arm*upper_axes[1][k];
        unit3(joint);
    } else {
        rag_carry(z,p->joint,transported);
        rag_joint_direction(z,index,joint);
    }
    if(length3(joint)>.5f && length3(transported)>.5f) transport_axes(transported,joint,axes);
    if(z->ragdoll==2) {
        Zombie standing=*z;
        standing.state=z->crippled?Z_CRAWLING:Z_WALKING;
        ZombiePart original[10];
        zombie_parts(&standing,original);
        float goal[3][3],discard[3],t=clampf(z->age/.42f,0,1);
        zombie_part_frame(&standing,&original[zombie_rag_piece(index)],discard,goal);
        for(int k=0;k<3;k++) axes[0][k]+=(goal[0][k]-axes[0][k])*t;
        if(unit3(axes[0])<.001f) memcpy(axes[0],goal[0],sizeof axes[0]);
        for(int k=0;k<3;k++) axes[1][k]+=(goal[1][k]-axes[1][k])*t;
        cross3(axes[0],axes[1],axes[2]);
        if(unit3(axes[2])<.001f) memcpy(axes,goal,sizeof goal);
        else cross3(axes[2],axes[0],axes[1]);
    }
}

static void rag_launch(Zombie *z,unsigned bits,float dx,float dz,float force) {
    ZombiePart parts[10];
    zombie_parts(z,parts);
    ZombiePose pose=zombie_pose(z);
    if(z->ragdoll==2) {
        float bases[RAGDOLL_PARTS][3][3];
        for(int i=0;i<RAGDOLL_PARTS;i++) if(bits&(1u<<i)) {
            ZombiePart part=parts[zombie_rag_piece(i)];
            zombie_rag_box(z,i,&part,bases[i]);
        }
        for(int i=0;i<RAGDOLL_PARTS;i++) if(bits&(1u<<i))
            memcpy(z->rag_points[i].basis,bases[i],sizeof bases[i]);
    }
    for(int i=0;i<RAGDOLL_PARTS;i++) if(bits&(1u<<i)) {
        RagdollPoint *point=&z->rag_points[i];
        ZombiePart part=parts[zombie_rag_piece(i)];
        if(!z->ragdoll) {
            rag_half_leg(i,&part);
            zombie_part_frame(z,&part,point->pos,point->basis);
            point->sy=part.sy; point->spin=0;
            if(i==0) { point->face_up=pose.lean>45; point->bite=z->bite_pose; }
        }
        float lift=force*(i<2?.30f:rag_leg(i)?.08f:.20f);
        float speed=force*(i<2?1.16f:rag_leg(i)?.72f:1.f);
        point->previous[0]=point->pos[0]-(dx*speed-dz*(i%2?.28f:-.28f))/120;
        point->previous[1]=point->pos[1]-lift/120;
        point->previous[2]=point->pos[2]-(dz*speed+dx*(i%2?.28f:-.28f))/120;
    }
}

static void detach_parts(Zombie *z,const Zombie *pose,unsigned bits,float dx,float dz,float force) {
    ZombiePart parts[10];
    zombie_parts(pose,parts);
    unsigned objects=rag_expand(bits);
    for(int i=0;i<RAGDOLL_PARTS;i++) if(objects&(1u<<i)) {
        ZombiePart p=parts[zombie_rag_piece(i)];
        RagdollPoint *point=&z->rag_points[i];
        if(pose->ragdoll) {
            zombie_rag_box(pose,i,&p,point->basis);
            point->pos[0]=p.x; point->pos[1]=p.y; point->pos[2]=p.z;
        } else {
            rag_half_leg(i,&p);
            zombie_part_frame(pose,&p,point->pos,point->basis);
            if(i==0) { point->face_up=zombie_pose(pose).lean>45; point->bite=pose->bite_pose; }
        }
        point->sy=p.sy; point->spin=0;
        point->previous[0]=point->pos[0]-dx*force/120;
        point->previous[1]=point->pos[1]-1.75f/120;
        point->previous[2]=point->pos[2]-dz*force/120;
    }
    for(int i=ZOMBIE_PARTS;i<RAGDOLL_PARTS;i++) if(objects&(1u<<i)) {
        RagdollPoint *lower=&z->rag_points[i];
        const RagdollPoint *upper=&z->rag_points[i-6];
        float span[]={lower->pos[0]-upper->pos[0],lower->pos[1]-upper->pos[1],lower->pos[2]-upper->pos[2]};
        lower->joint_length=length3(span);
    }
    z->detached|=bits;
}

static int can_knock_down(const Zombie *z) {
    return z->state!=Z_UNUSED && z->state!=Z_DEAD && z->state!=Z_RISING && !z->held && !z->tethered;
}

static void knock_down(Zombie *z,float dx,float dz,float force) {
    z->balance=0;
    int was_ragdoll=z->ragdoll;
    unsigned attached=((1u<<RAGDOLL_PARTS)-1)&~rag_expand(z->detached);
    rag_launch(z,attached,dx,dz,z->kind==MUSCLE?force*.67f:force);
    if(was_ragdoll!=1) {
        memcpy(z->rag_frame,z->rag_points[1].basis,sizeof z->rag_frame);
        for(int i=0;i<RAGDOLL_PARTS;i++) if(attached&(1u<<i)) {
            RagdollPoint *p=&z->rag_points[i];
            int joint=i==2?1:rag_parent[i];
            const RagdollPoint *parent=&z->rag_points[joint];
            float elbow=(i==7 || i==8)?parent->sy*zombie_size(z)*.46f:0;
            for(int k=0;k<3;k++) p->joint[k]=p->pos[k]-parent->pos[k]+elbow*parent->basis[1][k];
            p->joint_length=unit3(p->joint);
        }
    }
    z->ragdoll=1; z->state=Z_RAGDOLL; z->age=0;
    z->climbing=0; z->leap=0; z->mounted=0;
    z->grab_pose=0; z->bite_pose=0; z->knock_pose=0;
}

/* A geometria perto de cada corpo e reunida uma vez por passo. Cada
   consulta que sai dessa area considera o mapa inteiro. */
enum { RAG_NEAR_BOXES=160 };
typedef struct {
    const World *world;
    float xlo,xhi,zlo,zhi;
    int count;
    unsigned short boxes[RAG_NEAR_BOXES];
} RagWorld;

static void rag_near(RagWorld *scene,const World *w,const Zombie *z) {
    scene->world=w; scene->count=0;
    float xlo=FLT_MAX,zlo=FLT_MAX,xhi=-FLT_MAX,zhi=-FLT_MAX;
    unsigned mask=zombie_rag_mask(z);
    for(int i=0;i<RAGDOLL_PARTS;i++) if(mask&(1u<<i)) {
        const float *pos=z->rag_points[i].pos;
        xlo=fminf(pos[0],xlo); xhi=fmaxf(pos[0],xhi);
        zlo=fminf(pos[2],zlo); zhi=fmaxf(pos[2],zhi);
    }
    scene->xlo=xlo-.75f; scene->xhi=xhi+.75f;
    scene->zlo=zlo-.75f; scene->zhi=zhi+.75f;
    for(int i=0;i<w->box_count;i++) {
        const Box *b=&w->boxes[i];
        if(!b->solid || b->x+b->sx/2<scene->xlo || b->x-b->sx/2>scene->xhi ||
           b->z+b->sz/2<scene->zlo || b->z-b->sz/2>scene->zhi) continue;
        if(scene->count==RAG_NEAR_BOXES) { scene->count=-1; return; }
        scene->boxes[scene->count++]=(unsigned short)i;
    }
}

static int rag_near_contains(const RagWorld *scene,float x,float z,float radius) {
    return scene->count>=0 && x-radius>=scene->xlo && x+radius<=scene->xhi &&
           z-radius>=scene->zlo && z+radius<=scene->zhi;
}

static float rag_floor(const RagWorld *scene,float x,float z,float y) {
    if(!rag_near_contains(scene,x,z,.001f)) return world_surface(scene->world,x,z,y);
    return world_surface_boxes(scene->world,x,z,y,scene->boxes,scene->count);
}

static int rag_blocked(const RagWorld *scene,const float pos[3],float radius) {
    if(pos[1]<radius || fabsf(pos[0])+radius>MAP_EDGE || fabsf(pos[2])+radius>MAP_EDGE) return 1;
    const World *w=scene->world;
    int local=rag_near_contains(scene,pos[0],pos[2],radius);
    int count=local?scene->count:w->box_count;
    for(int i=0;i<count;i++) {
        const Box *b=&w->boxes[local?scene->boxes[i]:i];
        if(!b->solid || fabsf(pos[1]-b->y)>=b->sy/2+radius ||
           fabsf(pos[0]-b->x)>=b->sx/2+radius || fabsf(pos[2]-b->z)>=b->sz/2+radius) continue;
        float x=fmaxf(0,fabsf(pos[0]-b->x)-b->sx/2);
        float y=fmaxf(0,fabsf(pos[1]-b->y)-b->sy/2);
        float z=fmaxf(0,fabsf(pos[2]-b->z)-b->sz/2);
        if(x*x+y*y+z*z<radius*radius) return 1;
    }
    if(pos[1]-radius<2.4f)
        for(int i=0;i<w->house_count;i++)
            if(door_blocked(&w->houses[i],w->houses[i].door,pos[0],pos[2],radius)) return 1;
    return 0;
}

static void rag_move_point(const RagWorld *scene,float pos[3],const float move[3],float radius) {
    for(int k=0;k<3;k++) {
        if(fabsf(move[k])<.00001f) continue;
        float before=pos[k];
        pos[k]+=move[k];
        if(rag_blocked(scene,pos,radius)) pos[k]=before;
    }
}

static float rag_inverse_mass(const Zombie *z,int part) {
    float weight=z->ragdoll==2 && !rag_detached(z,part)?.25f:1.f;
    return weight/(rag_mass[part]*zombie_size(z));
}

static void rag_correct(Zombie *z,int part,const RagWorld *scene,const float correction[3],float preserve) {
    RagdollPoint *p=&z->rag_points[part];
    float before[]={p->pos[0],p->pos[1],p->pos[2]};
    rag_move_point(scene,p->pos,correction,rag_radius[part]*zombie_size(z));
    for(int k=0;k<3;k++) p->previous[k]+=(p->pos[k]-before[k])*preserve;
}

static void rag_pair(Zombie *z,const RagWorld *scene,int part,int parent,const float offset[3],float stiffness) {
    RagdollPoint *child=&z->rag_points[part],*root=&z->rag_points[parent];
    float a=rag_inverse_mass(z,part),b=rag_inverse_mass(z,parent),pull=a/(a+b);
    float correction[3],reaction[3];
    for(int k=0;k<3;k++) {
        float error=offset[k]-(child->pos[k]-root->pos[k]);
        correction[k]=error*pull*stiffness;
        reaction[k]=-error*(1-pull)*stiffness;
    }
    rag_correct(z,part,scene,correction,.76f);
    rag_correct(z,parent,scene,reaction,.76f);
}

static void rag_update_frame(Zombie *z) {
    float expected[3],current[3];
    rag_carry(z,z->rag_points[1].joint,expected);
    rag_joint_direction(z,1,current);
    if(length3(current)>.5f && length3(expected)>.5f) transport_axes(expected,current,z->rag_frame);

    /* Ombros e quadris transmitem torcao ao tronco sem permitir que a
       referencia do esqueleto vire de lado instantaneamente em uma pilha. */
    int left=!rag_detached(z,5) && !rag_detached(z,6)?5:3;
    if(rag_detached(z,left) || rag_detached(z,left+1)) return;
    float right[3];
    for(int k=0;k<3;k++) right[k]=z->rag_points[left+1].pos[k]-z->rag_points[left].pos[k];
    float y=dot3(right,z->rag_frame[1]);
    for(int k=0;k<3;k++) right[k]-=y*z->rag_frame[1][k];
    if(unit3(right)<.15f || dot3(right,z->rag_frame[0])<.25f) return;
    for(int k=0;k<3;k++) z->rag_frame[0][k]+=(right[k]-z->rag_frame[0][k])*.075f;
    unit3(z->rag_frame[0]);
    cross3(z->rag_frame[0],z->rag_frame[1],z->rag_frame[2]);
}

static void rag_limit_cone(float direction[3],const float center[3],float cosine) {
    float alignment=dot3(direction,center);
    if(alignment>=cosine) return;
    float tangent[3];
    for(int k=0;k<3;k++) tangent[k]=direction[k]-alignment*center[k];
    if(unit3(tangent)<.0001f) {
        const float perpendicular[]={fabsf(center[0])<.8f?1.f:0.f,fabsf(center[0])<.8f?0.f:1.f,0};
        cross3(center,perpendicular,tangent);
        unit3(tangent);
    }
    float side=sqrtf(1-cosine*cosine);
    for(int k=0;k<3;k++) direction[k]=center[k]*cosine+tangent[k]*side;
}

static void rag_limit_hinge(const Zombie *z,int knee,float direction[3],const float proximal[3]) {
    float bend[3];
    for(int k=0;k<3;k++) bend[k]=z->rag_frame[2][k]*(knee?-1.f:1.f);
    float along=dot3(bend,proximal);
    for(int k=0;k<3;k++) bend[k]-=along*proximal[k];
    if(unit3(bend)<.12f) {
        cross3(z->rag_frame[0],proximal,bend);
        if(unit3(bend)<.001f) return;
        if(!knee) for(int k=0;k<3;k++) bend[k]=-bend[k];
    }
    float x=dot3(direction,proximal),y=dot3(direction,bend);
    float angle=clampf(atan2f(y,x),-4*PI/180,(knee?138.f:145.f)*PI/180);
    /* Poucos graus de jogo lateral reproduzem a folga da articulacao. */
    float lateral[3];
    cross3(proximal,bend,lateral);
    float slack=clampf(dot3(direction,lateral),-.10f,.10f),plane=sqrtf(1-slack*slack);
    for(int k=0;k<3;k++)
        direction[k]=(proximal[k]*cosf(angle)+bend[k]*sinf(angle))*plane+lateral[k]*slack;
}

static void rag_skeleton(Zombie *z,const RagWorld *scene) {
    unsigned pieces=zombie_rag_mask(z);
    if(z->ragdoll==1) rag_update_frame(z);
    for(int i=0;i<RAGDOLL_PARTS;i++) if(pieces&(1u<<i)) {
        int parent=rag_parent[i];
        if(parent<0 || !(pieces&(1u<<parent)) || rag_detached(z,i)!=rag_detached(z,parent)) continue;
        int loose=rag_detached(z,i);
        /* Uma perna solta continua com coxa e canela ligadas pelo joelho. */
        if(loose && i<ZOMBIE_PARTS) continue;
        if(!loose && z->ragdoll!=1) continue;
        RagdollPoint *p=&z->rag_points[i],*q=&z->rag_points[parent];
        if(p->joint_length<.001f) continue;
        float direction[]={p->pos[0]-q->pos[0],p->pos[1]-q->pos[1],p->pos[2]-q->pos[2]};
        if(unit3(direction)<.001f) memcpy(direction,loose?p->basis[1]:p->joint,sizeof direction);
        if(!loose && i>=7) {
            int knee=i>=ZOMBIE_PARTS;
            ZombiePart upper={0};
            float axes[3][3],down[3],offset[3];
            zombie_rag_box(z,parent,&upper,axes);
            float size=zombie_size(z);
            float upper_length=upper.sy*size*(knee?.5f:.46f);
            float lower_length=knee?p->sy*size*.5f:p->joint_length;
            for(int k=0;k<3;k++) {
                down[k]=-axes[1][k];
                direction[k]=p->pos[k]-q->pos[k]-down[k]*upper_length;
            }
            if(unit3(direction)<.001f) memcpy(direction,down,sizeof down);
            rag_limit_hinge(z,knee,direction,down);
            for(int k=0;k<3;k++) offset[k]=down[k]*upper_length+direction[k]*lower_length;
            rag_pair(z,scene,i,parent,offset,.88f);
            continue;
        }
        if(!loose) {
            if(i==0) rag_limit_cone(direction,z->rag_frame[1],.68f);
            else if(i==3 || i==4 || i==5 || i==6) {
                float rest[3];
                rag_carry(z,p->joint,rest);
                rag_limit_cone(direction,rest,i<=4?.38f:-.22f);
            }
        }
        for(int k=0;k<3;k++) direction[k]*=p->joint_length;
        rag_pair(z,scene,i,parent,direction,.78f);
    }
}

static void rag_tick(Zombie *z,const RagWorld *scene,World *w,float dt) {
    z->slam=0;
    z->stun_hit=fmaxf(0,z->stun_hit-dt);
    unsigned bits=z->ragdoll==1?zombie_rag_mask(z):rag_expand(z->detached);
    float size=zombie_size(z);
    for(int i=0;i<RAGDOLL_PARTS;i++) if(bits&(1u<<i)) {
        RagdollPoint *p=&z->rag_points[i];
        float before[]={p->pos[0],p->pos[1],p->pos[2]};
        float radius=rag_radius[i]*size;
        float friction=rag_blocked(scene,(float[]){before[0],before[1]-.025f,before[2]},radius)?.82f:.99f;
        float move[]={(before[0]-p->previous[0])*friction,
                      (before[1]-p->previous[1])*.99f-14*dt*dt,
                      (before[2]-p->previous[2])*friction};
        if(i==1 || i==2 || i==0) {
            float next[]={before[0]+move[0],before[1]+move[1],before[2]+move[2]};
            float speed=length3(move)/dt;
            int ground_slam=z->tethered && move[1]<-.025f &&
                next[1]<rag_floor(scene,next[0],next[2],before[1])+.34f;
            if(speed>4 && (rag_blocked(scene,next,radius) || ground_slam)) {
                z->slam=fmaxf(speed,z->slam);
                if(speed>5.5f || (i==1 && speed>4.3f))
                    world_hit(w,next[0],next[1],next[2],move[0]/dt,move[1]/dt,move[2]/dt,radius+.01f,speed*1.45f);
            }
        }
        rag_move_point(scene,p->pos,move,radius);
        if(rag_detached(z,i) && !rag_leg(i))
            p->spin=remainderf(p->spin+430*hypotf(p->pos[0]-before[0],p->pos[2]-before[2]),360);
        memcpy(p->previous,before,sizeof before);
    }
    if(z->ragdoll==2) {
        Zombie standing=*z;
        standing.state=z->crippled?Z_CRAWLING:Z_WALKING;
        ZombiePart parts[10];
        zombie_parts(&standing,parts);
        float fraction=fminf(1,dt/fmaxf(dt,.42f-z->age+dt));
        for(int i=0;i<RAGDOLL_PARTS;i++) if(!rag_detached(z,i)) {
            ZombiePart part=parts[zombie_rag_piece(i)];
            rag_half_leg(i,&part);
            float goal[3],axes[3][3];
            zombie_part_frame(&standing,&part,goal,axes);
            RagdollPoint *p=&z->rag_points[i];
            for(int k=0;k<3;k++) {
                p->previous[k]=p->pos[k];
                p->pos[k]+=(goal[k]-p->pos[k])*fraction;
            }
        }
        if(z->age>=.42f) { z->ragdoll=0; z->age=0; z->state=standing.state; }
        return;
    }
    /* Ragdoll ativo. Os pes buscam apoio, o tronco tenta recuperar altura. */
    if(z->balance>0 && z->state==Z_RAGDOLL && !z->tethered) {
        z->balance=fmaxf(0,z->balance-dt);
        const float *base=z->rag_points[2].pos;
        float floor=rag_floor(scene,base[0],base[2],base[1]);
        float strength=z->balance/.68f;
        for(int k=0;k<RAGDOLL_PARTS;k++) if(!rag_detached(z,k)) {
            RagdollPoint *p=&z->rag_points[k];
            float y=(float[]){1.72f,1.27f,.89f,.61f,.61f,1.3f,1.3f,1.15f,1.15f,.24f,.24f}[k];
            float lift=clampf((floor+y*size-p->pos[1])*95,0,24)*strength;
            p->previous[1]-=(lift+10*strength)*dt*dt;
            if(k>=9) {
                float stride=sinf(z->age*16+(k==9?PI:0));
                float angle=z->yaw*PI/180;
                p->previous[0]-=sinf(angle)*stride*dt*dt*11;
                p->previous[2]-=cosf(angle)*stride*dt*dt*11;
            }
        }
    }
    rag_skeleton(z,scene);
    if(!z->ragdoll) return;
    const float *hip=z->rag_points[2].pos;
    float floor=rag_floor(scene,hip[0],hip[2],hip[1]+.01f);
    z->x=hip[0]; z->z=hip[2];
    z->elevation=fmaxf(0,hip[1]-.30f*size);
    if(z->state!=Z_RAGDOLL) return;
    /* Apoio de uma parte ainda ligada ao corpo. Nao conte membros soltos. */
    int supported=0;
    for(int i=0;i<RAGDOLL_PARTS && !supported;i++) if(!rag_detached(z,i)) {
        const float *p=z->rag_points[i].pos;
        float top=rag_floor(scene,p[0],p[2],p[1]+.01f);
        supported=p[1]-top<=rag_radius[i]*size+.055f;
    }
    if(z->tethered || !supported) { z->age=0; return; }
    if(z->age<1.30f || hip[1]>floor+.58f*size) return;
    static const float offsets[][2]={{0,0},{.36f,0},{0,.36f},{-.36f,0},{0,-.36f},
                                    {.32f,.32f},{-.32f,.32f},{-.32f,-.32f},{.32f,-.32f}};
    int choices=z->age>2.f?(int)(sizeof offsets/sizeof offsets[0]):1;
    for(int i=0;i<choices;i++) {
        float x=hip[0]+offsets[i][0],zz=hip[2]+offsets[i][1];
        if(fabsf(rag_floor(scene,x,zz,hip[1]+.01f)-floor)>.27f ||
           world_player_blocked(scene->world,x,floor+EYE_HEIGHT,zz,.36f)) continue;
        z->x=x; z->z=zz; z->elevation=floor;
        z->ragdoll=2; z->age=0; z->attack_left=fmaxf(z->attack_left,1.f);
        break;
    }
}

static float rag_contact(const Zombie *target,const RagdollPoint *point,float radius,const float velocity[3]) {
    ZombiePart parts[10];
    zombie_parts(target,parts);
    float scale=zombie_size(target),best=FLT_MAX;
    for(int part=0;part<ZOMBIE_PARTS;part++) {
        if(target->detached&(1u<<part)) continue;
        float center[3],axes[3][3],delta[3];
        zombie_part_frame(target,&parts[part],center,axes);
        for(int k=0;k<3;k++) delta[k]=point->previous[k]-center[k];
        if(dot3(delta,velocity)>=0) continue;
        float extent[]={parts[part].sx*.5f,parts[part].sy*.5f,parts[part].sz*.5f};
        float origin[3],direction[3];
        for(int k=0;k<3;k++) {
            extent[k]=extent[k]*scale+radius;
            origin[k]=dot3(delta,axes[k]); direction[k]=dot3(velocity,axes[k]);
        }
        float low[]={-extent[0],-extent[1],-extent[2]};
        float hit=ray_box(origin,direction,low,extent);
        if(hit<=1 && hit<best) best=hit;
    }
    return best;
}

static void rag_collisions(Enemies *e,const World *w,float dt) {
    unsigned long long moving=0;
    for(int i=0;i<BODY_COUNT;i++)
        if((e->zombies[i].ragdoll==1 || e->zombies[i].detached) && e->zombies[i].state!=Z_UNUSED) moving|=1ULL<<i;
    for(int i=0;i<BODY_COUNT;i++) if(moving&(1ULL<<i)) {
        Zombie *source=&e->zombies[i];
        float speed=0,dx=0,dz=0;
        Zombie *hit_zombie=NULL;
        unsigned pieces=source->ragdoll==1?zombie_rag_mask(source):rag_expand(source->detached);
        for(int part=0;part<RAGDOLL_PARTS;part++) {
            if(!(pieces&(1u<<part))) continue;
            RagdollPoint *point=&source->rag_points[part];
            float motion[3];
            for(int k=0;k<3;k++) motion[k]=point->pos[k]-point->previous[k];
            float magnitude=length3(motion)/dt;
            if(magnitude<=fmaxf(speed,1.75f)) continue;
            float radius=rag_radius[part]*zombie_size(source);
            for(int j=0;j<MAX_ZOMBIES;j++) {
                Zombie *target=&e->zombies[j];
                if(target==source || target->ragdoll || !can_knock_down(target)) continue;
                if(hypotf(target->x-point->pos[0],target->z-point->pos[2])>1.35f ||
                   fabsf(zombie_height(target)+1.f-point->pos[1])>2.f) continue;
                if(rag_contact(target,point,radius,motion)>1) continue;
                float to_target[]={target->x-point->pos[0],0,target->z-point->pos[2]};
                if(world_ray(w,point->pos,to_target,1)<.97f) continue;
                if(magnitude<=speed) continue;
                float horizontal=hypotf(motion[0],motion[2]);
                if(horizontal>.002f) { dx=motion[0]/horizontal; dz=motion[2]/horizontal; }
                else if(unit3(to_target)>.001f) { dx=to_target[0]; dz=to_target[2]; }
                else { dx=0; dz=0; }
                speed=magnitude; hit_zombie=target;
            }
        }
        if(!hit_zombie) continue;
        knock_down(hit_zombie,dx,dz,clampf(speed*.76f,2.4f,6.2f));
        for(int part=0;part<RAGDOLL_PARTS;part++) if(pieces&(1u<<part)) {
            RagdollPoint *p=&source->rag_points[part];
            for(int k=0;k<3;k++) p->previous[k]+=(p->pos[k]-p->previous[k])*.26f;
        }
    }
}

typedef struct {
    Zombie *zombie;
    const RagWorld *scene;
    int part,order;
    float axes[3][3],half[3],span[3],left;
} RagVolume;

static float rag_extent(const RagVolume *volume,const float axis[3]) {
    return volume->half[0]*fabsf(dot3(volume->axes[0],axis))+
           volume->half[1]*fabsf(dot3(volume->axes[1],axis))+
           volume->half[2]*fabsf(dot3(volume->axes[2],axis));
}

static const float *rag_center(const RagVolume *v) {
    return v->zombie->rag_points[v->part].pos;
}

static int rag_sort(const void *one,const void *two) {
    const RagVolume *a=one,*b=two;
    if(a->left!=b->left) return a->left<b->left?-1:1;
    return a->order-b->order;
}

/* Teste de eixos separadores para caixas orientadas. O eixo de menor
   penetracao fornece a normal usada pela separacao e pela transferencia de impulso. */
static int rag_overlap(const RagVolume *a,const RagVolume *b,const float delta[3],float normal[3],float *depth) {
    *depth=FLT_MAX;
    for(int i=0;i<15;i++) {
        float axis[3];
        if(i<3) memcpy(axis,a->axes[i],sizeof axis);
        else if(i<6) memcpy(axis,b->axes[i-3],sizeof axis);
        else {
            cross3(a->axes[(i-6)/3],b->axes[(i-6)%3],axis);
            if(unit3(axis)<.001f) continue;
        }
        float projected=dot3(delta,axis);
        float penetration=rag_extent(a,axis)+rag_extent(b,axis)-fabsf(projected);
        if(penetration<=0) return 0;
        if(penetration<*depth) {
            *depth=penetration;
            for(int k=0;k<3;k++) normal[k]=axis[k]*(projected<0?-1.f:1.f);
        }
    }
    return *depth<FLT_MAX;
}

static float rag_joint_slop(const RagVolume *a,const RagVolume *b) {
    if(a->zombie!=b->zombie || rag_detached(a->zombie,a->part)!=rag_detached(b->zombie,b->part)) return .003f;
    int child=rag_parent[a->part]==b->part?a->part:rag_parent[b->part]==a->part?b->part:-1;
    if(child<0) return .003f;
    static const float allowance[RAGDOLL_PARTS]={.065f,.065f,0,.055f,.055f,.065f,.065f,.105f,.105f,.052f,.052f};
    return allowance[child]*zombie_size(a->zombie);
}

static void rag_resolve_pair(const RagVolume *a,const RagVolume *b) {
    const float *ca=rag_center(a),*cb=rag_center(b);
    float delta[]={cb[0]-ca[0],cb[1]-ca[1],cb[2]-ca[2]};
    for(int k=0;k<3;k++) if(fabsf(delta[k])>=a->span[k]+b->span[k]) return;
    float normal[3],depth;
    if(!rag_overlap(a,b,delta,normal,&depth)) return;
    depth-=rag_joint_slop(a,b);
    if(depth<=0) return;
    float middle[]={(ca[0]+cb[0])*.5f,(ca[1]+cb[1])*.5f,(ca[2]+cb[2])*.5f};
    if(a->zombie!=b->zombie && rag_blocked(a->scene,middle,.025f)) return;
    float wa=rag_inverse_mass(a->zombie,a->part),wb=rag_inverse_mass(b->zombie,b->part);
    float ratio=wa/(wa+wb),correction[3],reaction[3],relative[3];
    RagdollPoint *pa=&a->zombie->rag_points[a->part],*pb=&b->zombie->rag_points[b->part];
    for(int k=0;k<3;k++) {
        correction[k]=-normal[k]*depth*ratio*.90f;
        reaction[k]=normal[k]*depth*(1-ratio)*.90f;
        relative[k]=(pb->pos[k]-pb->previous[k])-(pa->pos[k]-pa->previous[k]);
    }
    rag_correct(a->zombie,a->part,a->scene,correction,1);
    rag_correct(b->zombie,b->part,b->scene,reaction,1);
    float approach=dot3(relative,normal);
    if(approach>=0) return;
    for(int k=0;k<3;k++) {
        float change=normal[k]*approach*1.09f+(relative[k]-normal[k]*approach)*.13f;
        pa->previous[k]-=change*ratio;
        pb->previous[k]+=change*(1-ratio);
    }
}

static int rag_volumes(Enemies *e,const World *w,RagWorld scenes[],RagVolume volumes[]) {
    int count=0;
    for(int i=0;i<BODY_COUNT;i++) {
        Zombie *z=&e->zombies[i];
        if(z->state==Z_UNUSED || !(z->detached || z->ragdoll)) continue;
        unsigned mask=zombie_rag_mask(z);
        RagWorld *scene=&scenes[i];
        if(!scene->world) rag_near(scene,w,z);
        ZombiePart parts[10];
        zombie_parts(z,parts);
        float scale=zombie_size(z);
        for(int j=0;j<RAGDOLL_PARTS;j++) if(mask&(1u<<j)) {
            ZombiePart part=parts[zombie_rag_piece(j)];
            RagVolume *v=&volumes[count++];
            v->zombie=z; v->scene=scene; v->part=j; v->order=i*RAGDOLL_PARTS+j;
            zombie_rag_box(z,j,&part,v->axes);
            v->half[0]=part.sx*scale*.5f; v->half[1]=part.sy*scale*.5f; v->half[2]=part.sz*scale*.5f;
            for(int k=0;k<3;k++) {
                v->span[k]=0;
                for(int axis=0;axis<3;axis++) v->span[k]+=fabsf(v->axes[axis][k])*v->half[axis];
            }
            float floor=rag_floor(scene,part.x,part.z,part.y);
            float depth=floor+v->span[1]-part.y;
            if(depth>.004f) {
                RagdollPoint *p=&z->rag_points[j];
                float velocity=p->pos[1]-p->previous[1];
                rag_correct(z,j,scene,(float[]){0,fminf(.18f,depth),0},1);
                if(velocity<0) p->previous[1]=p->pos[1]+velocity*.09f;
            }
            v->left=part.x-v->span[0];
        }
    }
    return count;
}

static void rag_body_contacts(Enemies *e,const World *w,RagWorld scenes[]) {
    RagVolume volumes[BODY_COUNT*RAGDOLL_PARTS];
    for(int pass=0;pass<3;pass++) {
        int count=rag_volumes(e,w,scenes,volumes);
        if(!count) return;
        qsort(volumes,(size_t)count,sizeof volumes[0],rag_sort);
        for(int i=0;i<count;i++) for(int j=i+1;j<count;j++) {
            if(volumes[j].left>rag_center(&volumes[i])[0]+volumes[i].span[0]+.15f) break;
            rag_resolve_pair(&volumes[i],&volumes[j]);
        }
        if(pass<2) for(int i=0;i<BODY_COUNT;i++) {
            Zombie *z=&e->zombies[i];
            if(z->state!=Z_UNUSED && (z->ragdoll || z->detached)) rag_skeleton(z,&scenes[i]);
        }
    }
    for(int i=0;i<BODY_COUNT;i++) {
        Zombie *z=&e->zombies[i];
        if(z->state!=Z_UNUSED && z->ragdoll==1) {
            z->x=z->rag_points[2].pos[0]; z->z=z->rag_points[2].pos[2];
            z->elevation=fmaxf(0,z->rag_points[2].pos[1]-.30f*zombie_size(z));
        }
    }
}

static float part_ray(const ZombiePart *part,const float o[3],const float d[3],int half_leg,unsigned *mark) {
    float lo[]={-part->sx/2,-part->sy/2,-part->sz/2};
    float hi[]={part->sx/2,part->sy/2,part->sz/2};
    float t=ray_box(o,d,lo,hi);
    if(t==FLT_MAX || !mark) return t;
    float hit[3], nearest=FLT_MAX;
    int axis=0, sign=0;
    for(int k=0;k<3;k++) {
        hit[k]=o[k]+d[k]*t;
        float edge=fabsf(fabsf(hit[k])-hi[k]);
        if(edge<nearest) { axis=k; sign=hit[k]>=0; nearest=edge; }
    }
    if(half_leg) {
        /* Reprojeta os tiros da coxa e da canela no mesmo mapa de feridas. */
        int inner=axis==1 && (sign!=(half_leg>0));
        hit[1]+=half_leg*hi[1];
        hi[1]*=2;
        if(inner) { axis=fabsf(d[0])>fabsf(d[2])?0:2; sign=d[axis]<0; }
    }
    int u=(axis+1)%3,v=(axis+2)%3;
    unsigned row=(unsigned)clampf((hit[u]/hi[u]+1)*4,0,7);
    unsigned column=(unsigned)clampf((hit[v]/hi[v]+1)*4,0,7);
    *mark=(unsigned)(axis*2+sign)*4+row*32+column*256;
    return t;
}

static float zombie_ray_part(const Zombie *z,const float origin[3],const float direction[3],
                             HitRegion *region,int *part_index,unsigned *mark) {
    *region=HIT_NONE;
    if(z->state==Z_UNUSED) return FLT_MAX;
    float scale=zombie_size(z);
    ZombiePart parts[10]; int n=zombie_parts(z,parts); float best=FLT_MAX;
    if(z->ragdoll) n=RAGDOLL_PARTS;
    for(int i=0;i<n;i++) {
        if(rag_detached(z,i)) continue;
        ZombiePart shape=parts[zombie_rag_piece(i)],*b=&shape;
        float axes[3][3],center[3];
        if(z->ragdoll) {
            zombie_rag_box(z,i,b,axes);
            center[0]=b->x; center[1]=b->y; center[2]=b->z;
        } else zombie_part_frame(z,b,center,axes);
        float relative[]={origin[0]-center[0],origin[1]-center[1],origin[2]-center[2]};
        float local_o[3],local_d[3];
        for(int k=0;k<3;k++) {
            local_o[k]=dot3(axes[k],relative)/scale;
            local_d[k]=dot3(axes[k],direction)/scale;
        }
        unsigned hit_mark=0;
        int half_leg=z->ragdoll && rag_leg(i)?(i>=ZOMBIE_PARTS?-1:1):0;
        float t=part_ray(b,local_o,local_d,half_leg,&hit_mark);
        if(t<best) { best=t; *region=b->region; *part_index=zombie_rag_piece(i); *mark=hit_mark; }
    }
    return best;
}
float zombie_ray(const Zombie *z,const float origin[3],const float direction[3],HitRegion *region) {
    *region=HIT_NONE;
    if(z->state==Z_DEAD) return FLT_MAX;
    int index; unsigned mark;
    return zombie_ray_part(z,origin,direction,region,&index,&mark);
}

static float ray_triangle(const float o[3],const float d[3],const float a[3],const float b[3],const float c[3]) {
    float u[3],v[3],p[3],s[3],q[3];
    for(int i=0;i<3;i++) { u[i]=b[i]-a[i]; v[i]=c[i]-a[i]; s[i]=o[i]-a[i]; }
    p[0]=d[1]*v[2]-d[2]*v[1]; p[1]=d[2]*v[0]-d[0]*v[2]; p[2]=d[0]*v[1]-d[1]*v[0];
    float det=u[0]*p[0]+u[1]*p[1]+u[2]*p[2]; if(fabsf(det)<1e-7f) return FLT_MAX;
    float inv=1/det,t1=(s[0]*p[0]+s[1]*p[1]+s[2]*p[2])*inv; if(t1<0||t1>1) return FLT_MAX;
    q[0]=s[1]*u[2]-s[2]*u[1]; q[1]=s[2]*u[0]-s[0]*u[2]; q[2]=s[0]*u[1]-s[1]*u[0];
    float t2=(d[0]*q[0]+d[1]*q[1]+d[2]*q[2])*inv; if(t2<0||t1+t2>1) return FLT_MAX;
    float t=(v[0]*q[0]+v[1]*q[1]+v[2]*q[2])*inv;
    return t>=0?t:FLT_MAX;
}
float world_ray(const World *w,const float origin[3],const float direction[3],float maximum) {
    float best=maximum;
    if(direction[1]<-1e-7f) best=fminf(best,-origin[1]/direction[1]);
    for(int i=0;i<w->box_count;i++) {
        const Box *b=&w->boxes[i];
        if(w->broken[i/32]&(1u<<(i%32))) continue;
        float lo[]={b->x-b->sx/2,b->y-b->sy/2,b->z-b->sz/2};
        float hi[]={b->x+b->sx/2,b->y+b->sy/2,b->z+b->sz/2};
        best=fminf(best,ray_box(origin,direction,lo,hi));
    }
    for(int i=0;i<w->house_count;i++) {
        const House *h=&w->houses[i];
        float o[]={origin[0]-(h->x-.7f),origin[1],origin[2]-(h->z+h->d/2+.11f)};
        float d[]={direction[0],direction[1],direction[2]};
        inverse_yaw(o,h->door*90); inverse_yaw(d,h->door*90);
        const float lo[]={0,0,-.06f},hi[]={1.4f,2.4f,.06f};
        if(h->open!=2) best=fminf(best,ray_box(o,d,lo,hi));
        if(w->map==MAP_MANSION || (w->roofs&(1u<<i))) continue;
        float x=h->w/2+.3f,z=h->d/2+.3f;
        float v[6][3]={{h->x-x,h->h,h->z-z},{h->x+x,h->h,h->z-z},{h->x,h->h+1.4f,h->z-z},
                       {h->x-x,h->h,h->z+z},{h->x+x,h->h,h->z+z},{h->x,h->h+1.4f,h->z+z}};
        const int tri[6][3]={{0,1,2},{3,5,4},{0,3,5},{0,5,2},{1,2,5},{1,5,4}};
        for(int j=0;j<6;j++) best=fminf(best,ray_triangle(origin,direction,v[tri[j][0]],v[tri[j][1]],v[tri[j][2]]));
    }
    return best;
}
static void drop_loot(Enemies *e,const Zombie *z) {
    static const int bounty[]={1,3,10,5,3};
    int cash=e->wave.enabled?bounty[z->kind]:0;
    int vaccine=e->wave.enabled && z->kind!=COMMON && e->has_infected && rand01(e)<.1f;
    int ammo=rand01(e)<.01f?12:0;
    if(!cash && !vaccine && !ammo) return;
    for(int i=0;i<MAX_LOOT;i++) if(!(e->loot[i].cash||e->loot[i].vaccine||e->loot[i].ammo)) {
        e->loot[i]=(Loot){.x=z->x,.z=z->z,.cash=cash,.vaccine=vaccine,.ammo=ammo,.height=z->elevation};
        return;
    }
    unsigned slot=(unsigned)e->kills%MAX_LOOT;
    e->loot[slot].cash+=cash; e->loot[slot].vaccine|=vaccine; e->loot[slot].ammo+=ammo;
}
static int weapon_damage(Enemies *e,int index,HitRegion region,int weapon,const float direction[3]) {
    if(index<0||index>=MAX_ZOMBIES||region==HIT_NONE) return 0;
    Zombie *z=&e->zombies[index];
    if(z->state==Z_DEAD||z->state==Z_UNUSED) return 0;
    int head=region==HIT_HEAD, leg=region==HIT_LEG||region==HIT_OTHER_LEG;
    int power=weapon==RIFLE?2:1;
    z->flash=.16f; e->feedback=.6f; e->last_headshot=head;
    if(z->kind==MUSCLE && z->held && head && ++z->rescue_hits>=4) {
        z->severed=1; z->stun=3;
    }
    int dead=0;
    if(z->kind==MUSCLE) {
        z->damage+=weapon==SNIPER?(head?12:8):(head?3:2)*power;
        dead=z->damage>=24;
        /* O quarto acerto de resgate sempre deixa o captor atordoado. */
        if(z->held && z->severed && dead) { z->damage=23; dead=0; }
    } else if(weapon==SNIPER) dead=1;
    else if(z->kind==VIRAL) {
        z->damage+=(head?5:3)*power; dead=z->damage>=15;
    } else dead=head || (z->body_hits+=power)>=3;
    if(dead) {
        ZombiePose pose=zombie_pose(z); z->death_lean=pose.lean; z->death_y=pose.y;
        float elevation=zombie_height(z);
        if(z->state!=Z_RISING && z->ragdoll!=1) {
            float yaw=z->yaw*PI/180;
            float dx=direction?direction[0]:-sinf(yaw),dz=direction?direction[2]:-cosf(yaw);
            knock_down(z,dx,dz,weapon==SNIPER?2.f:1.35f);
        }
        z->elevation=elevation;
        z->leap=0; z->climbing=0;
        z->state=Z_DEAD; z->age=0; e->kills++;
        drop_loot(e,z);
        return 1;
    }
    if(leg && z->kind!=MUSCLE) {
        z->legs|=region==HIT_OTHER_LEG?2:1;
        if(!z->crippled && (z->kind!=VIRAL || z->legs==3)) {
            z->crippled=1;
            z->leap=0; z->climbing=0;
            if(z->state!=Z_RISING && !z->ragdoll) { z->state=Z_FALLING; z->age=0; }
        }
    }
    return 0;
}
int zombie_damage(Enemies *e,int index,HitRegion region) {
    return weapon_damage(e,index,region,PISTOL,NULL);
}
static float tether_ray(const Zombie *z,const float o[3],const float d[3],float limit) {
    if(z->kind!=SLIME || z->held!=2 || z->severed || z->state==Z_DEAD) return limit;
    for(int j=1;j<48;j++) {
        float t=j/48.f;
        float x=z->x+(z->tether_x-z->x)*t;
        float origin_y=z->elevation+1.21f,y=origin_y+(z->tether_y-origin_y)*t;
        float zz=z->z+(z->tether_z-z->z)*t;
        float lo[]={x-.12f,y-.12f,zz-.12f},hi[]={x+.12f,y+.12f,zz+.12f};
        float hit=ray_box(o,d,lo,hi);
        if(hit>.15f && hit<limit) limit=hit;
    }
    return limit;
}
static void blood_hit(Enemies *e,const float origin[3],const float direction[3],float hit,unsigned strength) {
    BloodImpact *p=&e->impacts[e->impact_cursor++%MAX_BLOOD];
    *p=(BloodImpact){origin[0]+direction[0]*hit,origin[1]+direction[1]*hit,
                     origin[2]+direction[2]*hit,0,strength,e->impact_cursor};
}

void blood_tick(Enemies *e,float dt) {
    unsigned count=e->impact_cursor<MAX_BLOOD?e->impact_cursor:MAX_BLOOD;
    for(unsigned i=0;i<count;i++) e->impacts[i].age+=dt;
}

static unsigned wound_level(Zombie *z,int piece,unsigned mark,unsigned power) {
    unsigned location=((unsigned)piece<<11)|mark;
    for(unsigned i=0;i<z->wound_count;i++) if((z->wounds[i]&~3u)==location) {
        unsigned level=(z->wounds[i]&3u)+power;
        if(level>3) level=3;
        z->wounds[i]=location|level;
        return level;
    }
    if(z->wound_count<MAX_WOUNDS) z->wounds[z->wound_count++]=location|power;
    return power;
}

static void lose_piece(Zombie *z,int piece,float dx,float dz,float speed) {
    if(piece==1 || piece==2 || piece<0 || piece>=ZOMBIE_PARTS) return;
    unsigned bits=1u<<piece;
    if(piece==5 || piece==6) bits|=1u<<(piece+2);
    bits&=~z->detached;
    if(!bits) return;
    Zombie pose=*z;
    detach_parts(z,&pose,bits,dx,dz,speed);
}

/* O slot do jogador continua reservado ate o resgate ou o renascimento. */
static void player_death(Enemies *e,Game *g,float dx,float dz,int piece,unsigned power) {
    Zombie *body=&e->zombies[MAX_ZOMBIES+g->slot];
    if(body->state==Z_DEAD) return;
    if(!g->fallen || !body->ragdoll)
        *body=(Zombie){.state=Z_WALKING,.x=g->x,.z=g->z,.yaw=90-g->yaw,
                       .elevation=g->y-EYE_HEIGHT-.44f*g->crouch};
    if(body->ragdoll!=1) knock_down(body,dx,dz,power?1.5f+power:1.1f);
    body->state=Z_DEAD; body->age=body->balance=0; body->tethered=0;
    body->tether_x=g->x; body->tether_z=g->z;
    if(g->torn) {
        lose_piece(body,5,-1,0,3); lose_piece(body,6,1,0,3);
    }
    if(piece>=0) {
        wound_level(body,piece,4u*5+32u*4+256u*4,power);
        body->part_damage[piece]=(unsigned char)power;
        if(power>=3) lose_piece(body,piece,dx,dz,5);
    }
    g->fallen=0; g->kick_pending=0; g->strike=0;
}
static int hit_corpse(Enemies *e,const float origin[3],const float direction[3],
                       float limit,unsigned power) {
    Zombie *target=NULL;
    unsigned mark=0; int piece=0;
    for(int i=0;i<BODY_COUNT;i++) {
        Zombie *z=&e->zombies[i];
        if(z->state!=Z_DEAD || (i<MAX_ZOMBIES && z->age>=4.5f)) continue;
        HitRegion region; unsigned location; int part;
        float t=zombie_ray_part(z,origin,direction,&region,&part,&location);
        if(t>=limit) continue;
        limit=t; target=z; mark=location; piece=part;
    }
    if(!target) return 0;
    unsigned level=wound_level(target,piece,mark,power);
    if(target>=e->zombies+MAX_ZOMBIES) {
        unsigned damage=target->part_damage[piece]+power;
        target->part_damage[piece]=(unsigned char)(damage>3?3:damage);
        if(damage>=3) lose_piece(target,piece,direction[0],direction[2],2.8f+power);
        for(int axis=0;axis<3;axis++)
            target->rag_points[piece].previous[axis]-=direction[axis]*power*.014f;
    }
    blood_hit(e,origin,direction,limit,level);
    return 1;
}

HitRegion enemies_fire(Enemies *e,Game *g,World *w) {
    return enemies_fire_team(e,g,w,NULL,0);
}

HitRegion enemies_fire_team(Enemies *e,Game *g,World *w,Combatant players[],int count_players) {
    if(e->health<=0||g->frenzy||infection_warning(g)||grapple_busy(e)||
       !world_weapon_allowed(w,g->weapon)||!game_shoot(g)) return HIT_NONE;
    static const float spread[4][2]={{-.015f,-.013f},{.019f,-.010f},{-.023f,.019f},{.014f,.021f}};
    HitRegion result=HIT_NONE;
    int count=g->weapon==SHOTGUN?4:1;
    unsigned power=g->weapon==SNIPER?3:g->weapon==RIFLE?2:1;
    for(int pellet=0;pellet<count;pellet++) {
        float a=g->yaw*PI/180,pitch=g->pitch*PI/180;
        if(count>1) { a+=spread[pellet][0]; pitch+=spread[pellet][1]; }
        float o[]={g->x,game_eye(g),g->z},d[]={cosf(a)*cosf(pitch),sinf(pitch),sinf(a)*cosf(pitch)};
        float best=world_ray(w,o,d,100);
        int index=-1, part_index=-1; unsigned mark=0; HitRegion region=HIT_NONE;
        for(int i=0;i<MAX_ZOMBIES;i++) {
            if(e->zombies[i].state==Z_DEAD) continue;
            HitRegion part; int piece; unsigned location;
            float t=zombie_ray_part(&e->zombies[i],o,d,&part,&piece,&location);
            if(t<best) { best=t; index=i; region=part; part_index=piece; mark=location; }
            t=tether_ray(&e->zombies[i],o,d,best);
            if(t<best) { best=t; index=i; region=HIT_NONE; }
        }
        Combatant *victim=NULL;
        for(int i=0;i<count_players;i++) {
            Combatant *player=&players[i];
            const Game *target=player->game;
            if(target==g || *player->health<=0 || (!target->frenzy && w->map!=MAP_YARD)) continue;
            float lo[]={target->x-.3f,target->y-EYE_HEIGHT,target->z-.3f};
            float hi[]={target->x+.3f,(target->fallen?lo[1]+.65f:game_eye(target)+.28f),target->z+.3f};
            float hit=ray_box(o,d,lo,hi);
            if(hit<best) { best=hit; victim=player; }
        }
        Campaign *c=&e->campaign;
        if(w->map==MAP_FOREST && c->deer_alive) {
            float lo[]={c->deer_x-.52f,.13f,c->deer_z-.52f};
            float hi[]={c->deer_x+.52f,1.43f,c->deer_z+.52f};
            float hit=ray_box(o,d,lo,hi);
            if(hit<best) {
                blood_hit(e,o,d,hit,1);
                c->deer_alive=0; c->hunted++;
                e->feedback=.6f; e->last_headshot=0;
                result=HIT_BODY;
                continue;
            }
        }
        if(hit_corpse(e,o,d,best,power)) continue;
        if(victim) {
            blood_hit(e,o,d,best,1);
            static const int damage[WEAPONS]={30,16,38,100};
            int head=w->map==MAP_YARD && !victim->game->fallen && o[1]+best*d[1]>=game_eye(victim->game)-.12f;
            int hit=damage[g->weapon]*(head?2:1);
            *victim->health=*victim->health>hit?*victim->health-hit:0;
            *victim->hurt=.45f;
            if(!*victim->health) {
                Game *v=victim->game;
                float h=o[1]+best*d[1]-(v->y-EYE_HEIGHT);
                float yaw=v->yaw*PI/180;
                float lateral=-(o[0]+best*d[0]-v->x)*sinf(yaw)+(o[2]+best*d[2]-v->z)*cosf(yaw);
                int piece=head?0:h<.85f-.35f*v->crouch?3+(lateral>0):fabsf(lateral)>.22f?5+(lateral>0):1;
                player_death(e,v,d[0],d[2],piece,g->weapon==SHOTGUN?3:power);
                grapple_release(e,victim->grab);
                victim->game->frenzy=victim->game->taps=0;
                victim->game->infection_clock=27;
            }
            e->feedback=.6f; e->last_headshot=head; result=head?HIT_HEAD:HIT_BODY;
            continue;
        }
        if(index<0) {
            if(best<99) world_hit(w,o[0]+best*d[0],o[1]+best*d[1],o[2]+best*d[2],
                                  d[0]*power*3,d[1]*power*3,d[2]*power*3,.025f,power);
            continue;
        }
        if(region==HIT_NONE) { blood_hit(e,o,d,best,1); e->zombies[index].severed=1; e->feedback=.6f; e->last_headshot=0; }
        else {
            Zombie *z=&e->zombies[index];
            unsigned level=wound_level(z,part_index,mark,power);
            unsigned damage=z->part_damage[part_index]+power;
            z->part_damage[part_index]=(unsigned char)(damage>3?3:damage);
            Zombie before_damage;
            if(part_index!=1 && part_index!=2 && (damage>=3 || g->weapon==SHOTGUN)) before_damage=*z;
            int dead=weapon_damage(e,index,region,g->weapon,d);
            int separable=part_index>=3 || (part_index==0 && dead);
            int detach=separable && (damage>=3 || (dead && g->weapon==SHOTGUN));
            if(detach) {
                unsigned bits=1u<<part_index;
                if(part_index==5 || part_index==6) bits|=1u<<(part_index+2);
                bits&=~z->detached;
                detach_parts(z,&before_damage,bits,d[0],d[2],2.8f+power);
                if(z->kind==MUSCLE && !dead && (region==HIT_LEG || region==HIT_OTHER_LEG)) {
                    z->crippled=1;
                    if(!z->ragdoll && !z->held && z->state!=Z_RISING) { z->state=Z_FALLING; z->age=0; }
                }
            }
            blood_hit(e,o,d,best,detach?3:level);
            result=region;
        }
    }
    if(g->weapon==SNIPER) game_reload(g);
    return result;
}
#include "melee.inc"
static void kick_contact(Enemies *e,Game *g,const World *w,int apply,Combatant team[],int count) {
    float a=g->yaw*PI/180,fx=cosf(a),fz=sinf(a),best=KICK_REACH;
    float origin[]={g->x,game_eye(g)-.55f,g->z};
    float impact[3]={0},impact_dir[2]={0};
    Zombie *target=NULL;
    for(int i=0;i<MAX_ZOMBIES;i++) {
        Zombie *z=&e->zombies[i];
        if(!can_knock_down(z)) continue;
        float dx=z->x-g->x,dz=z->z-g->z,distance=hypotf(dx,dz);
        if(distance>KICK_REACH+.9f || dx*fx+dz*fz<distance*.87f) continue;
        ZombiePart parts[10]; zombie_parts(z,parts);
        int piece=z->detached&(1u<<1)?2:1;
        float axes[3][3],center[3];
        if(z->ragdoll) {
            zombie_rag_box(z,piece,&parts[piece],axes);
            center[0]=parts[piece].x; center[1]=parts[piece].y; center[2]=parts[piece].z;
        } else zombie_part_frame(z,&parts[piece],center,axes);
        float direction[]={center[0]-origin[0],center[1]-origin[1],center[2]-origin[2]};
        if(fabsf(direction[1])>1.f || unit3(direction)<.001f) continue;
        HitRegion region;
        float hit=zombie_ray(z,origin,direction,&region);
        if(hit>=best || world_ray(w,origin,direction,hit)<hit-.005f) continue;
        best=hit; target=z;
        for(int k=0;k<3;k++) impact[k]=origin[k]+direction[k]*hit;
        float horizontal=hypotf(direction[0],direction[2]);
        impact_dir[0]=horizontal>.01f?direction[0]/horizontal:fx;
        impact_dir[1]=horizontal>.01f?direction[2]/horizontal:fz;
    }
    Game *friend=NULL;
    for(int i=0;i<count;i++) {
        Game *p=team[i].game;
        if(p==g || *team[i].health<=0 || p->fallen || p->frenzy || infection_warning(p) ||
           team[i].grab->state!=GRAB_NONE || team[i].grab->cooldown>0) continue;
        float dx=p->x-g->x,dz=p->z-g->z,d=hypotf(dx,dz);
        if(d<.001f || dx*fx+dz*fz<.87f*d || fabsf(p->y-g->y)>1.25f) continue;
        float dir[]={dx,p->y-.48f-origin[1],dz};
        unit3(dir);
        float lo[]={p->x-.30f,p->y-1.55f,p->z-.30f};
        float hi[]={p->x+.30f,p->y+.18f,p->z+.30f};
        float hit=ray_box(origin,dir,lo,hi);
        if(hit>=best || world_ray(w,origin,dir,hit)<hit-.005f) continue;
        best=hit; friend=p;
        for(int j=0;j<3;j++) impact[j]=origin[j]+dir[j]*hit;
        impact_dir[0]=dx/d; impact_dir[1]=dz/d;
    }
    if(!target && !friend) {
        float direction[]={fx,0,fz};
        g->kick_forward=fmaxf(.35f,world_ray(w,origin,direction,KICK_REACH));
        g->kick_side=0; g->kick_height=-.38f;
        return;
    }
    g->kick_forward=(impact[0]-g->x)*fx+(impact[2]-g->z)*fz;
    g->kick_side=(impact[2]-g->z)*fx-(impact[0]-g->x)*fz;
    g->kick_height=impact[1]-game_eye(g);
    if(!apply) return;
    if(friend) {
        target=&e->zombies[MAX_ZOMBIES+friend->slot];
        *target=(Zombie){.state=Z_WALKING,.x=friend->x,.z=friend->z,
                         .yaw=90-friend->yaw,.elevation=friend->y-EYE_HEIGHT};
        if(w->map==MAP_YARD) for(int j=0;j<count;j++) if(team[j].game==friend) {
            int damage=g->flying_kick?65:30;
            *team[j].health=*team[j].health>damage?*team[j].health-damage:0;
            *team[j].hurt=.4f; e->feedback=.4f; e->last_headshot=0;
        }
        friend->fallen=1;
        friend->kick_pending=friend->sprint=friend->running_jump=0;
        friend->slide=friend->crouch=friend->kick_left=friend->run_pose=friend->motion=friend->vy=0;
    }
    knock_down(target,impact_dir[0],impact_dir[1],g->flying_kick?20.f:8.f);
}

void enemies_interact(Enemies *e,Game *g,World *w) {
    if(game_near_door(g,w)>=0) { game_interact(g,w); return; }
    if(e->health<=0 || g->kick_left>0 || g->frenzy || infection_warning(g) || grapple_busy(e)) return;
    g->kick_left=KICK_SECONDS;
    g->kick_pending=1;
    g->flying_kick=!g->grounded && g->running_jump;
    kick_contact(e,g,w,0,NULL,0);
}

void enemies_kick_tick(Enemies *e,Game *g,const World *w) {
    kick_team(e,g,w,NULL,0);
}
void kick_team(Enemies *e,Game *g,const World *w,Combatant team[],int count) {
    if(!g->kick_pending) return;
    if(g->kick_left>KICK_SECONDS-KICK_IMPACT) {
        if(count>1) kick_contact(e,g,w,0,team,count);
        return;
    }
    g->kick_pending=0;
    if(e->health<=0 || grapple_busy(e) || g->frenzy || infection_warning(g)) return;
    kick_contact(e,g,w,1,team,count);
}

static void dirt_emit(Enemies *e,const Zombie *z) {
    for(int i=0;i<5;i++) {
        Dirt *p=&e->dirt[e->dirt_cursor++%MAX_DIRT];
        float a=rand01(e)*2*PI,r=.18f+rand01(e)*.35f;
        *p=(Dirt){z->x+cosf(a)*r,.04f,z->z+sinf(a)*r,
                  cosf(a)*(.4f+rand01(e)),1.4f+rand01(e)*2,sinf(a)*(.4f+rand01(e)),
                  .5f+rand01(e)*.4f,.04f+rand01(e)*.07f};
    }
}
static int clear_segment(const World *w,float x,float z,float tx,float tz,float radius) {
    float dx=tx-x,dz=tz-z; int steps=(int)(hypotf(dx,dz)/.18f)+1;
    for(int i=1;i<=steps;i++) if(world_blocked(w,x+dx*i/steps,z+dz*i/steps,radius)) return 0;
    return 1;
}
static int fits(const World *w,const Zombie *z,float x,float zz,float yaw) {
    if(world_player_blocked(w,x,EYE_HEIGHT+z->elevation,zz,z->kind==MUSCLE?.44f:.29f)) return 0;
    if(z->state==Z_CRAWLING) {
        float a=yaw*PI/180;
        if(world_blocked(w,x+sinf(a)*.65f,zz+cosf(a)*.65f,.27f) ||
           world_blocked(w,x-sinf(a)*.6f,zz-cosf(a)*.6f,.27f)) return 0;
    }
    return 1;
}
static void choose_direction(Enemies *e,const World *w,const Game *g,Zombie *z) {
    float dx=g->x-z->x,dz=g->z-z->z;
    if(hypotf(dx,dz)<12 && clear_segment(w,z->x,z->z,g->x,g->z,.34f)) {
        float len=hypotf(dx,dz); z->dir_x=len>.01f?dx/len:0; z->dir_z=len>.01f?dz/len:0; return;
    }
    int n=cell(z->x,z->z),best=-1; float score=FLT_MAX;
    /* Escolhe centro alcancavel com menor distancia global. A pequena busca
       local tambem recupera zumbis deslocados da grade pela separacao. */
    if(n>=0) for(int dzc=-1;dzc<=1;dzc++) for(int dxc=-1;dxc<=1;dxc++) {
        int x=n%NAV_SIZE+dxc,zz=n/NAV_SIZE+dzc;
        if(x<0||zz<0||x>=NAV_SIZE||zz>=NAV_SIZE) continue;
        int v=zz*NAV_SIZE+x;
        if(e->distance[v]<0 || !clear_segment(w,z->x,z->z,cell_x(v),cell_z(v),.30f)) continue;
        float dist=hypotf(cell_x(v)-z->x,cell_z(v)-z->z);
        if(dist<.04f) continue;
        float s=(float)e->distance[v]+dist*.1f;
        if(s<score) { score=s; best=v; }
    }
    z->dir_x=z->dir_z=0;
    if(best>=0) {
        dx=cell_x(best)-z->x; dz=cell_z(best)-z->z; float len=hypotf(dx,dz);
        z->dir_x=dx/len; z->dir_z=dz/len;
    }
}
static const Building *target_roof(const World *w,const Game *g) {
    for(int i=0;i<w->building_count;i++) {
        const Building *b=&w->buildings[i];
        if(g->y>=b->height+EYE_HEIGHT-.20f &&
           fabsf(g->x-b->x)<3.94f && fabsf(g->z-b->z)<3.94f) return b;
    }
    return NULL;
}

static int climb_wall(const World *w,Zombie *z,const Building *roof,float dt) {
    if(z->climbing) {
        const Building *b=&w->buildings[z->climbing-1];
        z->elevation=fminf(b->height,z->elevation+2.4f*dt);
        z->phase+=dt*10;
        if(z->elevation>=b->height) {
            float dx=z->climb_x-z->x,dz=z->climb_z-z->z;
            float distance=hypotf(dx,dz),step=1.75f*dt;
            if(distance<=step) {
                z->x=z->climb_x; z->z=z->climb_z; z->climbing=0;
            } else { z->x+=dx*step/distance; z->z+=dz*step/distance; }
        }
        return 1;
    }
    if(!roof || z->elevation>=roof->height-.1f) return 0;
    float x=z->x-roof->x, zz=z->z-roof->z;
    int side=fabsf(x)>fabsf(zz);
    float parallel=side?zz:x, perpendicular=side?x:zz;
    if(fabsf(parallel)>3.75f || fabsf(perpendicular)<3.27f ||
       fabsf(perpendicular)>4.85f) return 0;
    perpendicular=copysignf(3.40f,perpendicular);
    parallel=clampf(parallel,-2.95f,2.95f);
    /* O lado direito tem o vao da escada. Usa a faixa de laje lateral. */
    if(side && perpendicular>0) perpendicular=3.72f;
    if(!side && parallel>1.53f) parallel=1.35f;
    z->climb_x=roof->x+(side?perpendicular:parallel);
    z->climb_z=roof->z+(side?parallel:perpendicular);
    z->yaw=atan2f(z->climb_x-z->x,z->climb_z-z->z)*180/PI;
    z->climbing=(int)(roof-w->buildings)+1;
    return 1;
}

static int approach_roof(const World *w,Zombie *z,const Building *b) {
    float best=INFINITY, aim_x=0, aim_z=0;
    for(int side=0;side<4;side++) {
        float x=b->x,z_position=b->z;
        switch(side) {
        case 0: x-=4.55f; break;
        case 1: x+=4.55f; break;
        case 2: z_position-=4.55f; break;
        default: z_position+=4.55f; break;
        }
        float distance=hypotf(x-z->x,z_position-z->z);
        if(distance<best && clear_segment(w,z->x,z->z,x,z_position,.38f)) {
            best=distance; aim_x=x; aim_z=z_position;
        }
    }
    if(!isfinite(best) || best<.01f) return 0;
    z->dir_x=(aim_x-z->x)/best; z->dir_z=(aim_z-z->z)/best;
    return 1;
}

static void mansion_path(Enemies *e,World *w,Game *g,Zombie *z) {
    int up=g->y-EYE_HEIGHT>1.45f;
    float x=z->x,zz=z->z,tx=g->x,tz=g->z;
    if(w->houses[0].open!=2 && z->elevation<.01f && zz>7 && zz<8.6f && fabsf(x)<.95f &&
       fabsf(g->x)<9 && fabsf(g->z)<7 && w->houses[0].door<.8f)
        w->houses[0].open=1;
    if(up && z->elevation>2.92f && zz< -5.22f && fabsf(x)<1.8f && g->z> -5.22f) { tx=g->x<0?-2.f:2.f; tz=-6.1f; }
    else if(fabsf(x)<1.55f && zz< -1.84f && zz> -5.56f) {
        tx=0; tz=up?-6.1f:-1.4f;
        if(fabsf(g->x)<1.55f && g->z< -1.84f && g->z> -5.56f) tz=g->z;
    } else if(z->elevation>2.92f) {
        if(!up && zz< -5.55f && fabsf(x)<.6f) { tx=0; tz=-4.8f; }
        else {
            int ix=(int)roundf(x*2)+20,iz=(int)roundf(zz*2)+16,best=99999;
            for(int a=ix-1;a<=ix+1;a++) for(int b=iz-1;b<=iz+1;b++) {
                if(a<0 || a>=41 || b<0 || b>=33) continue;
                int d=e->upstairs[b*41+a];
                if(d<0 || d>=best) continue;
                best=d; tx=(a-20)*.5f; tz=(b-16)*.5f;
            }
            if(!best && up) { tx=g->x; tz=g->z; }
        }
    } else {
        Game goal=*g;
        if(up) { goal.x=0; goal.z=-1.5f; }
        if(!up || hypotf(x,zz+1.5f)>.55f) { choose_direction(e,w,&goal,z); return; }
        tx=0; tz=-2.5f;
    }
    float len=fmaxf(.001f,hypotf(tx-x,tz-zz));
    z->dir_x=(tx-x)/len; z->dir_z=(tz-zz)/len;
}

static int viral_leap(Enemies *e,const World *w,Zombie *z,int index,Combatant *target,float distance,float dt) {
    Game *g=target->game;
    if(z->kind!=VIRAL || z->state!=Z_WALKING || z->legs || z->climbing) { z->leap=0; return 0; }
    if(z->leap<=0) {
        if(z->attack_left>0 || distance>3.95f || distance<.68f || !g->grounded ||
           target->grab->state!=GRAB_NONE || target->grab->cooldown>0 ||
           fabsf(g->y-EYE_HEIGHT-z->elevation)>.24f) return 0;
        float dx=g->x-z->x,dz=g->z-z->z;
        float o[]={z->x,z->elevation+.94f,z->z};
        float d[]={dx/distance,0,dz/distance};
        if(world_ray(w,o,d,distance)<distance-.04f) return 0;
        z->leap_x=g->x-d[0]*.84f; z->leap_z=g->z-d[2]*.84f;
        z->yaw=atan2f(dx,dz)*180/PI;
        z->leap=VIRAL_LEAP_TIME;
        return 1;
    }
    float dx=z->leap_x-z->x,dz=z->leap_z-z->z;
    float far=hypotf(dx,dz), step=fminf(far,6.7f*dt);
    if(far>.001f) {
        float x=z->x+dx*step/far,zz=z->z+dz*step/far;
        if(fits(w,z,x,zz,z->yaw)) { z->x=x; z->z=zz; } else z->leap=dt;
    }
    z->leap=fmaxf(0,z->leap-dt);
    if(z->leap==0) {
        int primary=target->grab->state==GRAB_NONE;
        if(grapple_try_zombie(e,w,g,target->grab,*target->health,index)) {
            if(primary) { target->grab->prone=1; z->mounted=1; }
        } else z->attack_left=2;
    }
    return 1;
}

void enemies_update(Enemies *e,World *w,Game *g,float dt) {
    e->feedback=fmaxf(0,e->feedback-dt); e->hurt=fmaxf(0,e->hurt-dt);
    Combatant player={g,&e->grab,&e->health,&e->hurt};
    enemies_update_team(e,w,&player,1,dt);
}

void enemies_update_team(Enemies *e,World *w,Combatant players[],int count,float dt) {
    dt=clampf(dt,0,.02f);
    blood_tick(e,dt);
    world_debris(w,dt);
    RagWorld rag_scenes[BODY_COUNT]={0};
    for(int i=0;i<count;i++) {
        Game *g=players[i].game;
        Zombie *z=&e->zombies[MAX_ZOMBIES+g->slot];
        if(*players[i].health>0) {
            if(z->state==Z_DEAD) *z=(Zombie){0};
            continue;
        }
        if(players[i].grab->state==GRAB_FALL) continue;
        player_death(e,g,-cosf(g->yaw*PI/180),-sinf(g->yaw*PI/180),-1,0);
        /* O arrasto desloca as partes ligadas sem impulsionar os fragmentos. */
        for(int j=0;j<RAGDOLL_PARTS;j++) if(!rag_detached(z,j)) {
            RagdollPoint *pt=&z->rag_points[j];
            pt->pos[0]+=g->x-z->tether_x; pt->previous[0]+=g->x-z->tether_x;
            pt->pos[2]+=g->z-z->tether_z; pt->previous[2]+=g->z-z->tether_z;
        }
        z->tether_x=g->x; z->tether_z=g->z;
    }
    for(int id=MAX_ZOMBIES;id<BODY_COUNT && dt>0;id++) {
        Zombie *body=&e->zombies[id];
        if(body->state!=Z_DEAD) continue;
        body->age+=dt;
        rag_near(&rag_scenes[id],w,body);
        rag_tick(body,&rag_scenes[id],w,dt);
    }
    Combatant *anchor=NULL;
    for(int i=0;i<count;i++) if(*players[i].health>0) {
        if(!anchor || (anchor->grab->state!=GRAB_NONE && players[i].grab->state==GRAB_NONE))
            anchor=&players[i];
    }
    if(!anchor) { if(dt>0) rag_body_contacts(e,w,rag_scenes); return; }
    if(anchor->game->fallen || anchor->game->special>=2)
        for(int i=0;i<count;i++) if(*players[i].health>0 && !players[i].game->fallen && players[i].game->special<2) {
            anchor=&players[i]; break;
        }
    Game *g=anchor->game;
    int alive=enemies_alive(e);
    e->nav_left-=dt;
    if((alive || e->spawning) && e->nav_left<=0) {
        enemies_rebuild_nav(e,w,g); e->nav_left=.5f;
    }
    if(e->spawning && (!e->wave.enabled || e->wave.pending>0)) {
        e->spawn_left-=dt;
        if(e->spawn_left<=0) {
            if(alive<MAX_ZOMBIES) for(int attempt=0;attempt<120;attempt++) {
                float x=-34+rand01(e)*68,z=-34+rand01(e)*68;
                float d=hypotf(x-g->x,z-g->z); if(d>23) continue;
                if(enemies_spawn_at(e,w,g,x,z)) {
                    if(e->wave.enabled) e->wave.pending--;
                    break;
                }
            }
            e->spawn_left=e->wave.enabled?fmaxf(.5f,1.55f-.04f*e->wave.number):3.2f;
        }
    }
    for(int i=0;i<MAX_DIRT;i++) if(e->dirt[i].life>0) {
        Dirt *p=&e->dirt[i]; p->life-=dt; p->vy-=7*dt;
        p->x+=p->vx*dt; p->y+=p->vy*dt; p->z+=p->vz*dt;
        if(p->y<.025f) { p->y=.025f; p->vy=0; p->vx*=.9f; p->vz*=.9f; }
    }
    for(int i=0;i<count;i++) {
        Game *p=players[i].game;
        if(!p->fallen || *players[i].health<=0 || dt<=0) continue;
        int id=MAX_ZOMBIES+p->slot;
        Zombie *body=&e->zombies[id];
        body->age+=dt;
        rag_near(&rag_scenes[id],w,body);
        rag_tick(body,&rag_scenes[id],w,dt);
        /* Se o quadril ficar apoiado num obstaculo, busque piso livre ao redor. */
        if(body->ragdoll==1 && !body->tethered && body->age>3) {
            for(int k=0;k<96;k++) {
                float radius=.4f*(1+k/12), angle=k*PI/6;
                float x=body->x+radius*cosf(angle), z=body->z+radius*sinf(angle);
                float y=world_surface(w,x,z,body->elevation+.32f);
                if(world_player_blocked(w,x,y+EYE_HEIGHT,z,.36f)) continue;
                body->x=x; body->z=z; body->elevation=y; body->ragdoll=2; body->age=0;
                break;
            }
        }
        p->x=body->x; p->z=body->z; p->y=body->elevation+EYE_HEIGHT;
        p->fallen=body->ragdoll;
        if(!p->fallen) {
            body->state=Z_UNUSED; p->grounded=1;
            players[i].grab->cooldown=.6f;
        }
    }
    for(int i=0;i<MAX_ZOMBIES;i++) {
        Zombie *z=&e->zombies[i]; if(z->state==Z_UNUSED) continue;
        float old=z->age; z->age+=dt; z->flash=fmaxf(0,z->flash-dt);
        if(dt>0 && (z->ragdoll || z->detached)) {
            rag_near(&rag_scenes[i],w,z);
            rag_tick(z,&rag_scenes[i],w,dt);
        }
        if(z->state==Z_RAGDOLL) continue;
        if(z->state==Z_DEAD) {
            if(z->age>6) z->state=Z_UNUSED;
            if(!z->ragdoll && z->elevation>0)
                z->elevation=fmaxf(world_surface(w,z->x,z->z,z->elevation+.04f),z->elevation-dt*5);
            continue;
        }
        if(z->state==Z_RISING) {
            if((int)(old/.085f)!=(int)(z->age/.085f)) dirt_emit(e,z);
            if(z->age>=EMERGE_SECONDS) { z->state=z->crippled?Z_FALLING:Z_WALKING; z->age=0; }
            continue;
        }
        if(z->state==Z_FALLING) {
            if(z->age>=FALL_SECONDS) { z->state=Z_CRAWLING; z->age=0; }
            continue;
        }
        if(z->stun>0) {
            z->stun=fmaxf(0,z->stun-dt); z->knock_pose=z->stun/3;
            continue;
        }
        if(z->state==Z_STUNNED) {
            z->attack_left=fmaxf(0,z->attack_left-dt);
            z->flash=fmaxf(0,z->flash-dt);
            if(z->age>=1.2f) { z->state=z->crippled?Z_CRAWLING:Z_WALKING; z->age=0; }
            continue;
        }
        if(z->held || z->tethered) continue;
        Combatant *target=anchor;
        float best=INFINITY;
        for(int j=0;j<count;j++) {
            Combatant *candidate=&players[j];
            const Game *player=candidate->game;
            if(*candidate->health<=0 || player->fallen || player->special>=2) continue;
            float distance=hypotf(player->x-z->x,player->z-z->z);
            if(distance<best && (candidate==anchor || (distance<16 &&
               (target_roof(w,player) || clear_segment(w,z->x,z->z,player->x,player->z,.34f))))) {
                best=distance; target=candidate;
            }
        }

        if(target->game->fallen || target->game->special>=2) continue;
        Game *player=target->game;
        const Building *roof=target_roof(w,player);
        if(w->map==MAP_MANSION) {
            float floor=world_surface(w,z->x,z->z,z->elevation+.27f);
            z->elevation=fmaxf(floor,z->elevation-dt*8);
            if(z->elevation-floor<.27f) z->elevation=floor;
        }
        if(w->map==MAP_CITY) {
            if(climb_wall(w,z,roof,dt)) continue;
            if(z->elevation>0)
                z->elevation=fmaxf(world_surface(w,z->x,z->z,z->elevation+.12f),z->elevation-dt*7);
        }
        float dx=player->x-z->x,dz=player->z-z->z,dist=hypotf(dx,dz);
        z->attack_left=fmaxf(0,z->attack_left-dt);
        z->bite_pose=fmaxf(0,z->bite_pose-dt*3);
        if(viral_leap(e,w,z,i,target,dist,dt)) continue;
        if(dist<(z->kind==SLIME?6.f:1.15f) &&
           fabsf(player->y-EYE_HEIGHT-z->elevation)<.55f &&
           clear_segment(w,z->x,z->z,player->x,player->z,.05f)) {
            z->yaw=atan2f(dx,dz)*180/PI;
            if(z->kind==INFECTIOUS && target->grab->state==GRAB_NONE && z->attack_left<=0) {
                if(!player->hybrid) {
                    if(rand01(e)<.30f) {
                        player->hybrid=1+(int)(rand01(e)*3);
                        player->infected=player->frenzy=player->episodes=0;
                        player->infection_clock=0;
                    } else if(!player->infected) { player->infected=1; player->infection_clock=22; }
                }
                z->attack_left=4; z->bite_pose=1; *target->hurt=.35f;
            }
            if((z->kind!=INFECTIOUS || target->grab->state!=GRAB_NONE) &&
               grapple_try_zombie(e,w,player,target->grab,*target->health,i)) continue;
            if(dist<1.15f && fabsf(player->y-EYE_HEIGHT-z->elevation)<.26f) continue;
        }
        z->think_left-=dt;
        if(z->think_left<=0) {
            if(w->map==MAP_MANSION) mansion_path(e,w,player,z);
            else if(roof && z->elevation<.10f && fabsf(z->x-roof->x)<3.27f &&
               fabsf(z->z-roof->z)<3.27f) {
                float side=z->x>=roof->x?1.f:-1.f;
                Game approach=*player;
                approach.x=roof->x+side*3.53f; approach.z=z->z;
                choose_direction(e,w,&approach,z);
            } else if(z->elevation>0 && roof && z->elevation>=roof->height-.1f && dist>.01f) {
                z->dir_x=dx/dist; z->dir_z=dz/dist;
            } else if(!roof || !approach_roof(w,z,roof)) choose_direction(e,w,player,z);
            z->think_left=.12f;
        }
        float vx=z->dir_x,vz=z->dir_z;
        /* Separacao local impede todos os agentes de ocuparem o mesmo ponto. */
        for(int j=0;j<MAX_ZOMBIES;j++) if(j!=i) {
            const Zombie *other=&e->zombies[j];
            if(other->state==Z_UNUSED||other->state==Z_DEAD) continue;
            float sx=z->x-other->x,sz=z->z-other->z,d2=sx*sx+sz*sz;
            if(d2>.0001f && d2<.85f*.85f && fabsf(z->elevation-other->elevation)<.70f) { vx+=sx/d2*.25f; vz+=sz/d2*.25f; }
        }
        float len=hypotf(vx,vz); if(len<.001f) continue;
        vx/=len; vz/=len;
        float desired_yaw=atan2f(vx,vz)*180/PI;
        float yaw=z->yaw+remainderf(desired_yaw-z->yaw,360)*fminf(1,dt*14);
        float speed=z->state==Z_CRAWLING?.62f:1.5f;
        if(z->state!=Z_CRAWLING) {
            if(z->kind==VIRAL) speed=z->legs?2.3f:VIRAL_RUN_SPEED;
            else if(z->kind==MUSCLE) speed=.95f;
            else if(z->kind==SLIME) speed=1.25f;
        }
        float nx=z->x+vx*speed*dt,nz=z->z+vz*speed*dt;
        if(fits(w,z,nx,nz,yaw)) { z->x=nx; z->z=nz; z->yaw=yaw; }
        else {
            if(fits(w,z,nx,z->z,z->yaw)) z->x=nx;
            if(fits(w,z,z->x,nz,z->yaw)) z->z=nz;
            z->think_left=0;
        }
        z->phase+=dt*(z->state==Z_CRAWLING?5:z->kind==VIRAL?(z->legs?9:13):z->kind==MUSCLE?5.4f:8);
    }
    if(dt>0) {
        rag_collisions(e,w,dt);
        rag_body_contacts(e,w,rag_scenes);
    }
}


static void move_deer(Enemies *e,const World *w,Game *const alive[],int slots,float dt) {
    Campaign *c=&e->campaign;
    Game *closest=NULL;
    float best=INFINITY;
    for(int i=0;i<slots;i++) if(alive[i]) {
        float distance=hypotf(alive[i]->x-c->deer_x,alive[i]->z-c->deer_z);
        if(distance<best) { best=distance; closest=alive[i]; }
    }
    if(!closest) return;
    if(c->deer_wave!=e->wave.number) {
        c->deer_alive=0;
        for(int i=0;i<160;i++) {
            float a=rand01(e)*2*PI, d=6+rand01(e)*8;
            float x=closest->x+cosf(a)*d,z=closest->z+sinf(a)*d;
            if(world_blocked(w,x,z,.6f)) continue;
            c->deer_x=x; c->deer_z=z; c->deer_yaw=a*180/PI;
            c->deer_wave=e->wave.number; c->deer_alive=1;
            break;
        }
    }
    if(!c->deer_alive) return;
    float heading=c->deer_yaw*PI/180;
    if(hypotf(c->deer_x-closest->x,c->deer_z-closest->z)<16) heading=atan2f(c->deer_z-closest->z,c->deer_x-closest->x);
    for(int i=0;i<12;i++) {
        float angle=heading+((i+1)/2)*(i%2?1:-1)*PI/6;
        float x=c->deer_x+cosf(angle)*8.2f*dt,z=c->deer_z+sinf(angle)*8.2f*dt;
        if(world_blocked(w,x,z,.42f)) continue;
        c->deer_x=x; c->deer_z=z; c->deer_yaw=angle*180/PI;
        break;
    }
}

void campaign_update(Enemies *e,const World *w,Game *const alive[],int slots,float dt) {
    Campaign *c=&e->campaign;
    if(!e->wave.enabled || c->phase!=ROUTE_PLAY) return;
    if(w->map==MAP_CITY) {
        for(int i=0;i<w->supply_count;i++) {
            unsigned bit=1u<<i;
            if(c->collected&bit) continue;
            const Supply *item=&w->supplies[i];
            for(int j=0;j<slots;j++) if(alive[j] && hypotf(item->x-alive[j]->x,item->z-alive[j]->z)<1.1f) {
                c->collected|=bit;
                if(item->water) c->water++; else c->food++;
                break;
            }
        }
    } else if(w->map==MAP_FOREST && !e->wave.entry) move_deer(e,w,alive,slots,dt);
    else if(w->map==MAP_MANSION) {
        for(int i=0;i<TRAP_COUNT;i++) {
            if(c->traps[i]<=0) continue;
            c->traps[i]=fmaxf(1,c->traps[i]-dt);
            if(c->traps[i]>1 || e->wave.rest>0) continue;
            for(int j=0;j<MAX_ZOMBIES;j++) {
                Zombie *z=&e->zombies[j];
                if(z->held || (z->state!=Z_WALKING && z->state!=Z_CRAWLING) ||
                   hypotf(trap_sites[i][0]-z->x,trap_sites[i][1]-z->z)>(i==1?.82f:1.42f)) continue;
                if(i==1) {
                    weapon_damage(e,j,HIT_LEG,PISTOL,NULL);
                    if(z->state!=Z_DEAD) { z->stun=3; z->knock_pose=1; }
                } else weapon_damage(e,j,i==0?HIT_HEAD:HIT_BODY,i==0?SHOTGUN:SNIPER,NULL);
                c->traps[i]=i==1?7.f:10.f;
                break;
            }
        }
    }
}
