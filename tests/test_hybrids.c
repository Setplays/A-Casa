#include "lan.h"
#include <stdio.h>
#include <assert.h>
#include <math.h>
static Enemies e;
static Game g;
static World w;
static Lan lan;
static Zombie *setup(int hybrid,int kind,float d) {
    w=(World){0}; lan=(Lan){0}; game_init(&g); enemies_init(&e,1);
    g.fists=1; g.hybrid=hybrid;
    e.zombies[0]=(Zombie){.state=Z_WALKING,.kind=kind,.z=g.z-d};
    return e.zombies;
}
static void tick(int frames,int actions,float yaw,float pitch) {
    LanInput in={.yaw=yaw,.pitch=pitch,.actions=actions};
    while(frames--) lan_host_step(&lan,&g,&w,&e,&in,LAN_TICK);
}
static void mansion(int up) {
    setup(0,0,0); world_load(&w,MAP_MANSION);
    g.x=2; g.z=2; g.y+=up*3;
    e.zombies[0].state=Z_UNUSED;
    enemies_rebuild_nav(&e,&w,&g);
    assert(enemies_spawn_at(&e,&w,&g,0,12));
    e.zombies[0].kind=COMMON;
    for(int i=0;i<4200 && !grapple_busy(&e);i++) enemies_update(&e,&w,&g,LAN_TICK);
    Zombie *p=e.zombies;
    printf("Piso %d: %.2f %.2f %.2f, agarrou %d\n",up,p->x,p->elevation,p->z,grapple_busy(&e));
    assert(grapple_busy(&e));
}
int main(void) {
    setbuf(stdout,NULL);
    int outcome[4]={0};
    setup(0,INFECTIOUS,.9f);
    for(int i=0;i<10000;i++) {
        g.hybrid=g.infected=0; e.zombies[0].attack_left=0;
        enemies_update(&e,&w,&g,LAN_TICK);
        outcome[g.hybrid]++;
        assert(g.hybrid || g.infected);
    }
    printf("Mordidas %d normais, %d virais, %d musculosos, %d gosmentos\n",outcome[0],outcome[1],outcome[2],outcome[3]);
    assert(outcome[0]>6800 && outcome[0]<7200);
    for(int i=1;i<=3;i++) assert(outcome[i]>850 && outcome[i]<1150);
    mansion(0); mansion(1);
    world_load(&w,MAP_CITY); printf("Cidade %d paineis\n",w.box_count);
    for(int i=0;i<w.building_count;i++) {
        Building b=w.buildings[i];
        game_init(&g); g.sprint=1; g.x=b.x+2.38f; g.z=b.z+2.8f;
        for(int j=0;j<97;j++) game_move(&g,&w,LAN_TICK,1,0,0);
        assert(g.y>=b.height+EYE_HEIGHT-.01f);
        for(int j=0;j<97;j++) {
            if(j==60) g.y-=.45f;
            game_move(&g,&w,LAN_TICK,-1,0,0);
            assert(!world_player_blocked(&w,g.x,g.y,g.z,PLAYER_RADIUS));
        }
        assert(g.y<EYE_HEIGHT+.01f);
    }
    Zombie *z=setup(0,COMMON,1.9f);
    tick(20,LAN_AUTO_FIRE,-90,0);
    assert(z->balance>0 && z->ragdoll && g.combo==1 && g.magazine==12);
    tick(43,LAN_AUTO_FIRE,-90,0); assert(g.combo==2);
    tick(43,LAN_AUTO_FIRE,-90,0); assert(g.combo==3);
    z=setup(H_MUSCLE,COMMON,1.9f); tick(21,LAN_FIRE,-90,0);
    assert(z->state==Z_DEAD && z->burst_head && (z->detached&1));
    z=setup(H_SLIME,COMMON,4); tick(30,LAN_ALT,-90,0);
    assert(z->tethered && z->ragdoll && g.hooked);
    tick(32,LAN_ALT,0,0); assert(z->x>1);
    tick(55,LAN_ALT,0,-85); printf("Impacto %d\n",z->body_hits);
    assert(z->body_hits>0 || z->state==Z_DEAD);
    tick(1,0,0,0); assert(!g.special && !z->tethered);
    for(int giant=0;giant<2;giant++) {
        z=setup(H_VIRAL,giant?MUSCLE:COMMON,6);
        tick(1,LAN_ALT,-90,0); assert(g.special==2);
        tick(52,0,-90,0); assert(g.special==3);
        tick(135,0,-90,0); assert(!g.special && z->state==Z_DEAD);
    }
    setup(H_MUSCLE,COMMON,20);
    lan.members[1]=(LanMember){.game=g,.active=1,.player={.health=100}};
    lan.members[1].game.z=6.2f;
    w.boxes[w.box_count++]=(Box){.y=1.5f,.z=5.65f,.sx=4,.sy=3,.sz=.2f,.solid=BOX_GROUND};
    tick(42,LAN_FIRE,-90,0);
    assert(w.damage_id && lan.members[1].game.fallen && lan.members[1].player.health==100);
    puts("OK: casa, escadas, socos, hibridos e impactos.");
}
