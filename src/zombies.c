#include "zombies.h"
#include "grapple.h"
#include <math.h>
#include <string.h>
#include <float.h>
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
            players[i]->wallet+=50;
            memset(players[i]->ammo_taken,0,sizeof players[i]->ammo_taken);
        }
    }
}

MapId campaign_vote(Enemies *e,const unsigned choices[],unsigned mask,float dt) {
    Campaign *c=&e->campaign;
    if(c->phase!=ROUTE_VOTE) return MAP_HOME;
    int totals[2]={0};
    for(int option=0;option<2;option++) c->route_votes[option]&=mask;
    for(int i=0;i<4;i++) if(mask&(1u<<i)) {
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
    int dirty=!e->nav_valid;
    for(int i=0;i<w->house_count;i++)
        if(fabsf(e->nav_doors[i]-w->houses[i].door)>.001f) dirty=1;
    if(dirty) {
        for(int i=0;i<NAV_CELLS;i++) {
            e->blocked[i]=(unsigned char)world_blocked(w,cell_x(i),cell_z(i),.34f);
            e->edges[i]=0;
        }
        for(int n=0;n<NAV_CELLS;n++) if(!e->blocked[n]) {
            /* Testa cada aresta uma vez e registra os dois sentidos. */
            for(int d=1;d<=3;d+=2) {
                int v=neighbor(n,d); if(v<0||e->blocked[v]) continue;
                float mx=(cell_x(n)+cell_x(v))*.5f,mz=(cell_z(n)+cell_z(v))*.5f;
                if(!world_blocked(w,mx,mz,.34f)) {
                    e->edges[n]|=(unsigned char)(1u<<d);
                    e->edges[v]|=(unsigned char)(1u<<(d-1));
                }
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
float zombie_ray(const Zombie *z,const float origin[3],const float direction[3],HitRegion *region) {
    *region=HIT_NONE;
    if(z->state==Z_UNUSED||z->state==Z_DEAD) return FLT_MAX;
    ZombiePose p=zombie_pose(z);
    float scale=zombie_size(z);
    float o[]={(origin[0]-z->x)/scale,(origin[1]-zombie_height(z))/scale-p.y,(origin[2]-z->z)/scale};
    float d[]={direction[0]/scale,direction[1]/scale,direction[2]/scale};
    inverse_yaw(o,z->yaw); inverse_yaw(d,z->yaw);
    float a=p.lean*PI/180,y=o[1],zz=o[2];
    o[1]=cosf(a)*y+sinf(a)*zz+1; o[2]=-sinf(a)*y+cosf(a)*zz;
    y=d[1]; zz=d[2]; d[1]=cosf(a)*y+sinf(a)*zz; d[2]=-sinf(a)*y+cosf(a)*zz;
    ZombiePart parts[10]; int n=zombie_parts(z,parts); float best=FLT_MAX;
    for(int i=0;i<n;i++) {
        ZombiePart *b=&parts[i];
        float angle=b->angle*PI/180,cosine=cosf(angle),sine=sinf(angle);
        float y=o[1]-b->y,z=o[2]-b->z;
        float origin_part[]={o[0]-b->x,cosine*y+sine*z,-sine*y+cosine*z};
        float direction_part[]={d[0],cosine*d[1]+sine*d[2],-sine*d[1]+cosine*d[2]};
        float lo[]={-b->sx/2,-b->sy/2,-b->sz/2};
        float hi[]={b->sx/2,b->sy/2,b->sz/2};
        float t=ray_box(origin_part,direction_part,lo,hi);
        if(t<best) { best=t; *region=b->region; }
    }
    return best;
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
        best=fminf(best,ray_box(o,d,lo,hi));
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
static int weapon_damage(Enemies *e,int index,HitRegion region,int weapon) {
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
        z->elevation=zombie_height(z);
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
            if(z->state!=Z_RISING) { z->state=Z_FALLING; z->age=0; }
        }
    }
    return 0;
}
int zombie_damage(Enemies *e,int index,HitRegion region) {
    return weapon_damage(e,index,region,PISTOL);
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
static void blood_hit(Enemies *e,const float origin[3],const float direction[3],float hit) {
    BloodImpact *p=&e->impacts[e->impact_cursor++%MAX_BLOOD];
    *p=(BloodImpact){origin[0]+direction[0]*hit,origin[1]+direction[1]*hit,
                     origin[2]+direction[2]*hit,0};
}

void blood_tick(Enemies *e,float dt) {
    unsigned count=e->impact_cursor<MAX_BLOOD?e->impact_cursor:MAX_BLOOD;
    for(unsigned i=0;i<count;i++) e->impacts[i].age+=dt;
}

HitRegion enemies_fire(Enemies *e,Game *g,const World *w) {
    return enemies_fire_team(e,g,w,NULL,0);
}

HitRegion enemies_fire_team(Enemies *e,Game *g,const World *w,Combatant players[],int count_players) {
    if(e->health<=0||g->frenzy||infection_warning(g)||grapple_busy(e)||
       !world_weapon_allowed(w,g->weapon)||!game_shoot(g)) return HIT_NONE;
    static const float spread[4][2]={{-.015f,-.013f},{.019f,-.010f},{-.023f,.019f},{.014f,.021f}};
    HitRegion result=HIT_NONE;
    int count=g->weapon==SHOTGUN?4:1;
    for(int pellet=0;pellet<count;pellet++) {
        float a=g->yaw*PI/180,pitch=g->pitch*PI/180;
        if(count>1) { a+=spread[pellet][0]; pitch+=spread[pellet][1]; }
        float o[]={g->x,g->y,g->z},d[]={cosf(a)*cosf(pitch),sinf(pitch),sinf(a)*cosf(pitch)};
        float best=world_ray(w,o,d,100);
        int index=-1; HitRegion region=HIT_NONE;
        for(int i=0;i<MAX_ZOMBIES;i++) {
            HitRegion part; float t=zombie_ray(&e->zombies[i],o,d,&part);
            if(t<best) { best=t; index=i; region=part; }
            t=tether_ray(&e->zombies[i],o,d,best);
            if(t<best) { best=t; index=i; region=HIT_NONE; }
        }
        Combatant *victim=NULL;
        for(int i=0;i<count_players;i++) {
            Combatant *player=&players[i];
            const Game *target=player->game;
            if(target==g || *player->health<=0 || !target->frenzy) continue;
            float lo[]={target->x-.3f,target->y-EYE_HEIGHT,target->z-.3f};
            float hi[]={target->x+.3f,target->y+.28f,target->z+.3f};
            float hit=ray_box(o,d,lo,hi);
            if(hit<best) { best=hit; victim=player; }
        }
        Campaign *c=&e->campaign;
        if(w->map==MAP_FOREST && c->deer_alive) {
            float lo[]={c->deer_x-.52f,.13f,c->deer_z-.52f};
            float hi[]={c->deer_x+.52f,1.43f,c->deer_z+.52f};
            float hit=ray_box(o,d,lo,hi);
            if(hit<best) {
                blood_hit(e,o,d,hit);
                c->deer_alive=0; c->hunted++;
                e->feedback=.6f; e->last_headshot=0;
                result=HIT_BODY;
                continue;
            }
        }
        if(victim) {
            blood_hit(e,o,d,best);
            static const int damage[WEAPONS]={30,16,38,100};
            *victim->health=*victim->health>damage[g->weapon]?*victim->health-damage[g->weapon]:0;
            *victim->hurt=.45f;
            if(!*victim->health) {
                grapple_release(e,victim->grab);
                victim->game->frenzy=victim->game->taps=0;
                victim->game->infection_clock=27;
            }
            e->feedback=.6f; e->last_headshot=0; result=HIT_BODY;
            continue;
        }
        if(index<0) continue;
        if(region==HIT_NONE) { blood_hit(e,o,d,best); e->zombies[index].severed=1; e->feedback=.6f; e->last_headshot=0; }
        else { blood_hit(e,o,d,best); weapon_damage(e,index,region,g->weapon); result=region; }
    }
    if(g->weapon==SNIPER) game_reload(g);
    return result;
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

void enemies_update(Enemies *e,const World *w,Game *g,float dt) {
    e->feedback=fmaxf(0,e->feedback-dt); e->hurt=fmaxf(0,e->hurt-dt);
    Combatant player={g,&e->grab,&e->health,&e->hurt};
    enemies_update_team(e,w,&player,1,dt);
}

void enemies_update_team(Enemies *e,const World *w,Combatant players[],int count,float dt) {
    dt=clampf(dt,0,.02f);
    blood_tick(e,dt);
    Combatant *anchor=NULL;
    for(int i=0;i<count;i++) if(*players[i].health>0) {
        if(!anchor || (anchor->grab->state!=GRAB_NONE && players[i].grab->state==GRAB_NONE))
            anchor=&players[i];
    }
    if(!anchor) return;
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
    for(int i=0;i<MAX_ZOMBIES;i++) {
        Zombie *z=&e->zombies[i]; if(z->state==Z_UNUSED) continue;
        float old=z->age; z->age+=dt; z->flash=fmaxf(0,z->flash-dt);
        if(z->state==Z_DEAD) {
            if(z->age>6) z->state=Z_UNUSED;
            if(z->elevation>0)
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
        if(z->held) continue;
        Combatant *target=anchor;
        float best=INFINITY;
        for(int j=0;j<count;j++) {
            Combatant *candidate=&players[j];
            const Game *player=candidate->game;
            if(*candidate->health<=0) continue;
            float distance=hypotf(player->x-z->x,player->z-z->z);
            if(distance<best && (candidate==anchor || (distance<16 &&
               (target_roof(w,player) || clear_segment(w,z->x,z->z,player->x,player->z,.34f))))) {
                best=distance; target=candidate;
            }
        }

        Game *player=target->game;
        const Building *roof=target_roof(w,player);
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
                if(!player->infected) { player->infected=1; player->infection_clock=22; }
                z->attack_left=4; z->bite_pose=1; *target->hurt=.35f;
            }
            if((z->kind!=INFECTIOUS || target->grab->state!=GRAB_NONE) &&
               grapple_try_zombie(e,w,player,target->grab,*target->health,i)) continue;
            if(dist<1.15f) continue;
        }
        z->think_left-=dt;
        if(z->think_left<=0) {
            if(roof && z->elevation<.10f && fabsf(z->x-roof->x)<3.27f &&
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
                    weapon_damage(e,j,HIT_LEG,PISTOL);
                    if(z->state!=Z_DEAD) { z->stun=3; z->knock_pose=1; }
                } else weapon_damage(e,j,i==0?HIT_HEAD:HIT_BODY,i==0?SHOTGUN:SNIPER);
                c->traps[i]=i==1?7.f:10.f;
                break;
            }
        }
    }
}
