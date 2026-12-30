#include "zombies.h"
#include "grapple.h"
#include <assert.h>
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static Enemies e;
static World w;
static Game g;
static void reset(void) { w=(World){0}; game_init(&g); g.x=0; g.z=6; enemies_init(&e,1234); }
static Zombie *target(void) {
    Zombie *z=&e.zombies[0]; *z=(Zombie){0}; z->state=Z_WALKING; return z;
}
static void advance(float seconds) {
    for(int i=0;i<(int)ceilf(seconds*120);i++) { enemies_update(&e,&w,&g,1.0f/120); grapple_update(&e,&w,&g,1.0f/120); }
}
static void aim(float x,float y,float z) {
    float dx=x-g.x,dy=y-g.y,dz=z-g.z;
    g.yaw=atan2f(dz,dx)*180/PI; g.pitch=atan2f(dy,hypotf(dx,dz))*180/PI;
    g.shot_left=0;
}
static void test_damage(void) {
    reset(); Zombie *z=target();
    assert(zombie_damage(&e,0,HIT_HEAD)); assert(z->state==Z_DEAD && e.kills==1);
    assert(!zombie_damage(&e,0,HIT_HEAD)); assert(e.kills==1);
    reset(); z=target();
    assert(!zombie_damage(&e,0,HIT_BODY)); assert(!zombie_damage(&e,0,HIT_BODY));
    assert(z->state==Z_WALKING && z->body_hits==2);
    assert(zombie_damage(&e,0,HIT_BODY)); assert(e.kills==1);
    reset(); z=target();
    assert(!zombie_damage(&e,0,HIT_LEG)); assert(z->state==Z_FALLING && z->body_hits==1);
    advance(.7f); assert(z->state==Z_CRAWLING);
    assert(!zombie_damage(&e,0,HIT_BODY)); assert(zombie_damage(&e,0,HIT_LEG));
    assert(z->state==Z_DEAD && z->body_hits==3);
    reset(); z=target(); zombie_damage(&e,0,HIT_LEG); advance(.7f);
    assert(zombie_damage(&e,0,HIT_HEAD)); assert(z->state==Z_DEAD);
    reset(); z=target(); z->state=Z_RISING; z->age=2.8f;
    zombie_damage(&e,0,HIT_LEG); advance(1); assert(z->state==Z_CRAWLING);
}
static void test_raycast(void) {
    reset(); Zombie *z=target(); g.y=1.78f; aim(0,1.78f,0);
    assert(enemies_fire(&e,&g,&w)==HIT_HEAD); assert(z->state==Z_DEAD && g.magazine==11);
    reset(); z=target(); g.y=1.3f; aim(0,1.3f,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY); assert(z->body_hits==1);
    assert(enemies_fire(&e,&g,&w)==HIT_NONE && z->body_hits==1); /* cadencia */
    g.shot_left=0; g.reloading=1;
    assert(enemies_fire(&e,&g,&w)==HIT_NONE && g.magazine==11);
    reset(); z=target(); g.x=.16f; g.y=.42f; aim(.16f,.42f,0);
    assert(enemies_fire(&e,&g,&w)==HIT_LEG && z->state==Z_FALLING);
    reset(); z=target(); z->state=Z_CRAWLING;
    float origin[]={0,1.78f,6},dir[]={0,0,-1}; HitRegion part;
    assert(zombie_ray(z,origin,dir,&part)==FLT_MAX); /* antiga cabeca nao existe */
    for(int j=0;j<3;j++) {
        z->yaw=j*45.0f;
        float a=z->yaw*PI/180;
        float hx=sinf(a)*.78f,hz=cosf(a)*.78f,hy=.36f;
        float o[]={hx+sinf(a)*4,hy,hz+cosf(a)*4};
        float d[]={-sinf(a),0,-cosf(a)};
        assert(zombie_ray(z,o,d,&part)<FLT_MAX && part==HIT_HEAD);
    }
    /* Um tiro atinge somente o primeiro alvo. */
    reset(); z=target(); e.zombies[1]=*z; e.zombies[1].z=-3;
    g.y=1.3f; aim(0,1.3f,0); assert(enemies_fire(&e,&g,&w)==HIT_BODY);
    assert(z->body_hits==1 && e.zombies[1].body_hits==0);
    /* Bloqueio por parede e por porta, inclusive com folha aberta. */
    reset(); z=target(); w.box_count=1; w.boxes[0]=(Box){0,1,3,2,2,.2f,0,0,0,1,TEX_NONE};
    g.y=1.3f; aim(0,1.3f,0); assert(enemies_fire(&e,&g,&w)==HIT_NONE && z->body_hits==0);
    reset(); z=target(); w.house_count=1; w.houses[0]=(House){0,0,6,6,3,1,0,0};
    g.y=1.3f; aim(0,1.3f,0); assert(enemies_fire(&e,&g,&w)==HIT_NONE);
    w.houses[0].door=1; g.shot_left=0;
    assert(enemies_fire(&e,&g,&w)==HIT_BODY);
    float ro[]={-.7f,1.2f,6},rd[]={0,0,-1};
    assert(world_ray(&w,ro,rd,100)<3); /* folha aberta continua bloqueando */
    reset(); z=target(); z->state=Z_RISING; z->age=0;
    g.y=1.7f; aim(0,-1,0); assert(enemies_fire(&e,&g,&w)==HIT_NONE); /* solo */
}
static void test_spawn_and_ai(void) {
    reset(); enemies_rebuild_nav(&e,&w,&g);
    assert(!e.spawning && enemies_alive(&e)==0);
    advance(1); assert(enemies_alive(&e)==0);
    assert(!enemies_spawn_at(&e,&w,&g,0,7)); /* distancia minima */
    assert(enemies_spawn_at(&e,&w,&g,0,-4));
    assert(e.zombies[0].state==Z_RISING);
    advance(1.5f); assert(e.zombies[0].state==Z_RISING && g.x==0 && e.health==100);
    int dirt=0; for(int i=0;i<MAX_DIRT;i++) dirt+=e.dirt[i].life>0; assert(dirt>0);
    advance(1.6f); assert(e.zombies[0].state==Z_WALKING);
    reset(); enemies_toggle(&e); advance(.5f); assert(enemies_alive(&e)==1);
    enemies_toggle(&e); advance(4); assert(enemies_alive(&e)==1); /* OFF para novos apenas */
    reset(); g.z=4; Zombie *z=target(); z->z=-4;
    w.box_count=1; w.boxes[0]=(Box){0,1,0,4,2,.25f,0,0,0,1,TEX_NONE};
    for(int i=0;i<120*12;i++) {
        enemies_update(&e,&w,&g,1.0f/120); grapple_update(&e,&w,&g,1.0f/120);
        assert(!world_blocked(&w,z->x,z->z,.28f));
    }
    assert(e.health<100); /* contornou o obstaculo e alcancou jogador */
    reset(); g.z=4; z=target(); z->state=Z_CRAWLING; z->z=-4;
    w.box_count=1; w.boxes[0]=(Box){0,1,0,4,2,.25f,0,0,0,1,TEX_NONE};
    advance(25); assert(e.health<100); /* rastejando tambem contorna a parede */
    reset(); z=target(); z->z=5.4f;
    w.box_count=1; w.boxes[0]=(Box){0,1,5.7f,4,2,.1f,0,0,0,1,TEX_NONE};
    advance(.5f); assert(e.health==100); /* nao ataca atraves da parede */
    reset(); z=target(); z->z=5.0f; advance(.1f); assert(e.grab.state==GRAB_ENTER && e.health==100);
    advance(.5f); assert(e.grab.state==GRAB_MASH && e.health==100);
    advance(4.5f); assert(e.health==0);
    reset(); z=target(); zombie_damage(&e,0,HIT_HEAD); advance(6.1f);
    assert(z->state==Z_UNUSED); /* slot reutilizavel */
    /* Com o jogador numa casa fechada, spawn externo sem caminho e rejeitado.
       Abrir a porta invalida o cache e libera o caminho. */
    reset(); world_init(&w); g.z=1.5f; enemies_rebuild_nav(&e,&w,&g);
    assert(!enemies_spawn_at(&e,&w,&g,0,12));
    w.houses[0].door=1; enemies_rebuild_nav(&e,&w,&g);
    assert(enemies_spawn_at(&e,&w,&g,0,12));
    reset(); enemies_toggle(&e);
    for(int i=0;i<120*20;i++) { enemies_update(&e,&w,&g,1.0f/120); assert(enemies_alive(&e)<=MAX_ZOMBIES); }
}
static void kick(void) {
    enemies_interact(&e,&g,&w);
    assert(g.kick_pending);
    while(g.kick_pending) {
        game_update(&g,&w,1.f/120,0,0,0);
        enemies_kick_tick(&e,&g,&w);
    }
}

static void test_chain_and_model(void) {
    for(int kind=COMMON;kind<=INFECTIOUS;kind++) {
        reset();
        Zombie *z=target();
        z->kind=kind; z->z=3.05f; z->phase=1.3f; z->yaw=37;
        ZombiePart original[10]; zombie_parts(z,original);
        float centers[ZOMBIE_PARTS][3],axes[ZOMBIE_PARTS][3][3];
        for(int i=0;i<ZOMBIE_PARTS;i++) zombie_part_frame(z,&original[i],centers[i],axes[i]);
        /* A antecipacao comeca primeiro, e a queda so ocorre no contato. */
        enemies_interact(&e,&g,&w);
        assert(z->state==Z_WALKING && g.kick_pending);
        if(kind==COMMON) assert(g.kick_forward>2.6f && g.kick_forward<KICK_REACH);
        while(g.kick_pending) {
            game_update(&g,&w,1.f/120,0,0,0);
            enemies_kick_tick(&e,&g,&w);
        }
        assert(z->state==Z_RAGDOLL);
        for(int i=0;i<RAGDOLL_PARTS;i++) {
            int logical=zombie_rag_piece(i);
            ZombiePart part=original[logical];
            float basis[3][3]; zombie_rag_box(z,i,&part,basis);
            float offset=0;
            if(logical==3 || logical==4) offset=original[logical].sy*(i>=ZOMBIE_PARTS?-.25f:.25f);
            assert(part.sx==original[logical].sx && part.sz==original[logical].sz);
            assert(part.sy==original[logical].sy*(offset!=0?.5f:1.f));
            float position[]={part.x,part.y,part.z};
            for(int axis=0;axis<3;axis++)
                assert(fabsf(position[axis]-centers[logical][axis]-offset*zombie_size(z)*axes[logical][1][axis])<.0001f);
            for(int row=0;row<3;row++) for(int axis=0;axis<3;axis++)
                assert(fabsf(basis[row][axis]-axes[logical][row][axis])<.0001f);
        }
    }
    for(int wall=0;wall<2;wall++) {
        reset();
        Zombie *z=target(); z->z=3.6f;
        e.zombies[1]=(Zombie){.state=Z_WALKING,.z=2.45f,.x=.08f,.stun=2};
        e.zombies[2]=(Zombie){.state=Z_WALKING,.z=1.40f,.x=.12f,.stun=2};
        e.zombies[3]=(Zombie){.state=Z_WALKING,.z=2.f,.x=1.6f,.stun=2};
        if(wall) w.boxes[w.box_count++]=(Box){.y=1.5f,.z=3.03f,.sz=.10f,.sx=5,.sy=3,.solid=BOX_GROUND};
        kick();
        advance(.6f);
        assert(z->state==Z_RAGDOLL);
        assert((e.zombies[1].state==Z_RAGDOLL)==(!wall || w.damage_id>0));
        assert((e.zombies[2].state==Z_RAGDOLL)==(!wall || w.damage_id>0));
        assert(e.zombies[3].state==Z_WALKING);
    }
    reset(); target()->z=2.1f;
    kick();
    assert(e.zombies[0].state==Z_WALKING); /* Fora do alcance. */
}

static void test_multiple_wounds(void) {
    reset();
    Zombie *z=target(); z->kind=MUSCLE;
    g.y=1.72f; g.x=-.31f; aim(g.x,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY && z->wound_count==1);
    unsigned first=z->wounds[0];
    g.x=.31f; aim(g.x,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY && z->wound_count==2);
    unsigned second=z->wounds[1];
    assert((first>>11)==1 && (second>>11)==1 && first!=second && z->wounds[0]==first);
    g.x=-.31f; aim(g.x,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY && z->wound_count==2);
    assert(z->wounds[0]==first+1 && z->wounds[1]==second);
    g.z=-6; aim(g.x,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY && z->wound_count==3);
    assert(((z->wounds[2]>>2)&7)!=((first>>2)&7));

    reset(); z=target();
    g.y=1.78f; aim(0,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_HEAD && z->state==Z_DEAD);
    unsigned fatal=z->wounds[0];
    g.y=1.30f; aim(0,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_NONE);
    assert(e.kills==1 && z->wound_count==2 && z->wounds[0]==fatal && (z->wounds[1]>>11)==1);
}

static void test_kick_and_local_damage(void) {
    reset();
    Zombie *z=target(); z->z=4.5f;
    e.zombies[1]=(Zombie){.state=Z_WALKING,.x=1.5f,.z=6};
    kick();
    assert(g.kick_left>KICK_SECONDS-.2f && z->state==Z_RAGDOLL && e.zombies[1].state==Z_WALKING);
    assert(z->rag_points[0].pos[1]>z->rag_points[2].pos[1]);
    advance(.4f);
    assert(z->z<3.8f && e.health==100 && enemies_alive(&e)==2);
    assert(z->rag_points[0].pos[1]<1.6f);
    advance(.8f); assert(z->ragdoll==1);
    advance(1.7f);
    assert(z->state==Z_WALKING || z->state==Z_CRAWLING);

    reset(); z=target(); z->z=4.5f;
    w.boxes[w.box_count++]=(Box){.y=1,.z=5.2f,.sx=4,.sy=2,.sz=.15f,.solid=BOX_GROUND};
    kick();
    assert(z->state==Z_WALKING); /* O chute nao atravessa obstaculos. */

    reset(); z=target(); z->z=4.5f;
    w.boxes[w.box_count++]=(Box){.y=1.5f,.z=3.8f,.sx=4,.sy=3,.sz=.15f,.solid=BOX_GROUND};
    kick(); advance(.5f);
    assert(w.damage_id && w.fragments[0].size>0 && !w.boxes[0].solid && z->rag_points[2].pos[2]<3.8f);

    reset(); z=target(); z->kind=MUSCLE; g.x=-.68f; g.y=1.72f;
    aim(g.x,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_BODY);
    assert((z->wounds[0]&3)==1 && (z->wounds[0]>>11)==5 && z->wound_count==1 && e.impacts[0].strength==1);
    g.shot_left=0; assert(enemies_fire(&e,&g,&w)==HIT_BODY);
    assert((z->wounds[0]&3)==2 && e.impacts[1].strength==2);
    g.shot_left=0; assert(enemies_fire(&e,&g,&w)==HIT_BODY);
    assert(z->detached==((1u<<5)|(1u<<7)) && e.impacts[2].strength==3);
    g.shot_left=0; assert(enemies_fire(&e,&g,&w)==HIT_NONE);
    float y=z->rag_points[5].pos[1];
    advance(.3f);
    assert(fabsf(z->rag_points[5].pos[1]-y)>.05f);
}

static void place_head(Zombie *z,float x,float y,float zz,float velocity) {
    RagdollPoint *head=&z->rag_points[0];
    head->pos[0]=x; head->pos[1]=y; head->pos[2]=zz;
    memcpy(head->previous,head->pos,sizeof head->pos);
    head->previous[0]-=velocity/120;
    memcpy(head->basis,(float[3][3]){{1,0,0},{0,1,0},{0,0,1}},sizeof head->basis);
    head->sy=.42f;
    z->detached|=1u;
}

static void test_ragdoll_contacts(void) {
    reset();
    Zombie *z=target();
    z->z=3.6f;
    kick();
    assert(z->ragdoll==1);
    /* Mesmo apos uma espera longa, uma queda no ar reinicia o prazo. */
    for(int i=0;i<RAGDOLL_PARTS;i++) {
        z->rag_points[i].pos[1]+=9;
        z->rag_points[i].previous[1]+=9;
    }
    z->age=3.1f; advance(.1f);
    assert(z->age==0 && z->ragdoll==1);
    reset(); z=target(); z->z=3.6f; kick();
    /* Sobrepoe uma cabeca solta ao proprio torax e verifica a separacao. */
    for(int i=0;i<RAGDOLL_PARTS;i++)
        memcpy(z->rag_points[i].previous,z->rag_points[i].pos,sizeof z->rag_points[i].pos);
    const RagdollPoint *body=&z->rag_points[1];
    place_head(z,body->pos[0]+.28f,body->pos[1],body->pos[2],-2);
    advance(.035f);
    assert(z->rag_points[0].pos[0]-body->pos[0]>.43f);
    /* A cabeca tambem esbarra no braco quando o contato nao envolve o torax. */
    const RagdollPoint *arm=&z->rag_points[7];
    place_head(z,arm->pos[0]-.19f,arm->pos[1],arm->pos[2],1);
    advance(.025f);
    float gap=hypotf(z->rag_points[0].pos[0]-arm->pos[0],
                    z->rag_points[0].pos[2]-arm->pos[2]);
    assert(gap>.24f);

    reset();
    z=target(); z->state=Z_DEAD;
    Zombie *other=&e.zombies[1]; other->state=Z_DEAD;
    place_head(z,-.27f,1,0,5);
    place_head(other,.27f,1,0,-5);
    advance(.08f);
    assert(other->rag_points[0].pos[0]-z->rag_points[0].pos[0]>.40f);
    assert(z->rag_points[0].pos[0]<=z->rag_points[0].previous[0]+.001f);
    assert(other->rag_points[0].pos[0]>=other->rag_points[0].previous[0]-.001f);

    reset(); z=target(); z->z=3.6f;
    kick();
    other=&e.zombies[1]; *other=*z;
    for(int i=0;i<RAGDOLL_PARTS;i++) {
        memcpy(z->rag_points[i].previous,z->rag_points[i].pos,sizeof z->rag_points[i].pos);
        other->rag_points[i].pos[0]+=.39f;
        memcpy(other->rag_points[i].previous,other->rag_points[i].pos,sizeof other->rag_points[i].pos);
    }
    advance(.05f);
    assert(other->rag_points[1].pos[0]-z->rag_points[1].pos[0]>.53f);

    reset(); z=target(); g.y=1.78f; g.weapon=SNIPER;
    aim(0,g.y,0);
    assert(enemies_fire(&e,&g,&w)==HIT_HEAD);
    assert(z->state==Z_DEAD && z->detached==1u && z->ragdoll==1);
    assert(zombie_rag_mask(z)==(1u<<RAGDOLL_PARTS)-1);
}

static void test_knee_limits(void) {
    reset();
    Zombie *z=target(); z->z=3.55f;
    kick();
    assert(z->ragdoll==1);
    for(int i=0;i<RAGDOLL_PARTS;i++) {
        z->rag_points[i].pos[1]+=1.f;
        memcpy(z->rag_points[i].previous,z->rag_points[i].pos,sizeof z->rag_points[i].pos);
    }
    RagdollPoint *thigh=&z->rag_points[3],*shin=&z->rag_points[9];
    float forward[3];
    memcpy(forward,z->rag_frame[2],sizeof forward);
    for(int k=0;k<3;k++) shin->pos[k]=thigh->pos[k]+forward[k]*.34f;
    memcpy(shin->previous,shin->pos,sizeof shin->pos);
    advance(.075f);
    ZombiePart part={0};
    float upper_axes[3][3],lower_axes[3][3],knee_gap[3],extension=0;
    zombie_rag_box(z,3,&part,upper_axes);
    float upper_half=part.sy*.5f;
    zombie_rag_box(z,9,&part,lower_axes);
    float lower_half=part.sy*.5f;
    for(int k=0;k<3;k++) {
        knee_gap[k]=thigh->pos[k]-upper_axes[1][k]*upper_half-shin->pos[k]-lower_axes[1][k]*lower_half;
        extension-=(lower_axes[1][k]-upper_axes[1][k])*z->rag_frame[2][k];
    }
    assert(sqrtf(knee_gap[0]*knee_gap[0]+knee_gap[1]*knee_gap[1]+knee_gap[2]*knee_gap[2])<.12f);
    assert(extension<.21f);
}

int main(void) {
    test_damage(); test_raycast(); test_spawn_and_ai(); test_kick_and_local_damage(); test_chain_and_model(); test_multiple_wounds();
    test_ragdoll_contacts(); test_knee_limits();
    puts("OK: headshot, 3 acertos, pernas/queda/rastejo, hitboxes por pose, parede/porta/solo, cadencia, spawn, terra, BFS, agarramento e reciclagem.");
    return 0;
}
