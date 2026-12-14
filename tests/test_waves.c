#include "grapple.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
static Enemies e;
static World w;
static Game a,b;

static Zombie *target(int kind) {
    enemies_init(&e,19); game_init(&a); game_init(&b);
    e.zombies[0]=(Zombie){.kind=kind,.state=Z_WALKING,.z=0};
    return &e.zombies[0];
}
static void fire(int weapon,float height,int count) {
    a.weapon=weapon; a.magazine=weapons[weapon].capacity;
    a.y=height; a.z=3; a.yaw=-90;
    for(int i=0;i<count;i++) {
        a.shot_left=0; a.reloading=0; a.magazine=weapons[weapon].capacity;
        assert(enemies_fire(&e,&a,&w)!=HIT_NONE);
    }
}
int main(void) {
    Zombie *z=target(VIRAL);
    assert(!zombie_damage(&e,0,HIT_LEG) && z->legs==1 && !z->crippled);
    assert(!zombie_damage(&e,0,HIT_LEG) && !z->crippled);
    assert(!zombie_damage(&e,0,HIT_OTHER_LEG) && z->crippled && z->state==Z_FALLING);
    z=target(VIRAL);
    for(int i=0;i<2;i++) assert(!zombie_damage(&e,0,HIT_HEAD));
    assert(zombie_damage(&e,0,HIT_HEAD));
    z=target(MUSCLE);
    for(int i=0;i<11;i++) assert(!zombie_damage(&e,0,HIT_BODY));
    assert(zombie_damage(&e,0,HIT_BODY));
    z=target(MUSCLE);
    for(int i=0;i<7;i++) assert(!zombie_damage(&e,0,HIT_HEAD));
    assert(zombie_damage(&e,0,HIT_HEAD));
    z=target(MUSCLE); a.z=1;
    assert(grapple_try_start(&e,&w,&a,0));
    for(int i=0;i<4;i++) assert(!zombie_damage(&e,0,HIT_HEAD));
    grapple_update(&e,&w,&a,.01f);
    assert(!grapple_busy(&e) && z->stun==3);
    z=target(MUSCLE); fire(SNIPER,1.30f*zombie_size(z),2);
    assert(z->state!=Z_DEAD); fire(SNIPER,1.30f*zombie_size(z),1); assert(z->state==Z_DEAD);
    z=target(MUSCLE); fire(SNIPER,1.78f*zombie_size(z),1);
    assert(z->state!=Z_DEAD); fire(SNIPER,1.78f*zombie_size(z),1); assert(z->state==Z_DEAD);
    z=target(COMMON); fire(RIFLE,1.30f,1); assert(z->body_hits==2);
    z=target(COMMON); fire(SHOTGUN,1.30f,1); assert(z->state==Z_DEAD);
    z=target(SLIME); b.z=4; assert(grapple_try_start(&e,&w,&b,0));
    grapple_update(&e,&w,&b,.015f); assert(b.z<4 && z->held==2);
    a.x=-4; a.z=2; a.y=1.23f; a.yaw=0;
    Grapple pull=e.grab; e.grab=(Grapple){.owner=-1};
    enemies_fire(&e,&a,&w); assert(z->severed);
    e.grab=pull; grapple_update(&e,&w,&b,.015f); assert(!grapple_busy(&e));
    z=target(INFECTIOUS); a.z=.95f;
    enemies_update(&e,&w,&a,.01f); assert(a.infected && e.health==100 && !grapple_busy(&e));
    a.infection_clock=2; b.z=1.1f;
    assert(infection_tick(&e,&a,&b,&w,0,.01f) && infection_warning(&a) && !a.frenzy);
    a.infection_clock=0;
    assert(infection_tick(&e,&a,&b,&w,0,.01f) && !b.infected && a.episodes==1);
    assert(infection_tick(&e,&a,&b,&w,8,.01f));
    assert(!infection_tick(&e,&a,&b,&w,1,.01f));
    a.infection_clock=0; assert(infection_tick(&e,&a,&b,&w,9,.01f) && a.episodes==2);
    e.loot[0]=(Loot){a.x,a.z,3,1}; loot_collect(&e,&a);
    assert(!a.infected && !a.frenzy && a.wallet==3 && !e.loot[0].vaccine);
    z=target(VIRAL); wave_start(&e);
    zombie_damage(&e,0,HIT_HEAD); zombie_damage(&e,0,HIT_HEAD); zombie_damage(&e,0,HIT_HEAD);
    assert(e.loot[0].cash==3);
    e.wave.pending=0; wave_tick(&e,(Game *[]){&a,&b},2,0,.01f); assert(e.wave.rest==60);
    wave_tick(&e,(Game *[]){&a,&b},2,1,.01f); assert(e.wave.votes==1 && e.wave.number==1);
    wave_tick(&e,(Game *[]){&a,&b},2,2,.01f); assert(e.wave.rest==0 && e.wave.number==2 && e.wave.pending==12);
    assert(weapons[PISTOL].ammo_price==25 && weapons[SHOTGUN].ammo_price==40);
    assert(weapons[RIFLE].ammo_price==50 && weapons[SNIPER].ammo_price==150);
    assert(weapons[PISTOL].price==0 && weapons[SHOTGUN].price==250 && weapons[RIFLE].price==350);
    a.wallet=1800; assert(game_buy(&a,SNIPER) && a.wallet==1200 && a.weapon==SNIPER);
    assert(game_buy(&a,WEAPONS+SNIPER) && a.wallet==1050);
    assert(!game_buy(&a,SNIPER)); assert(game_equip(&a,PISTOL) && a.magazine==12);
    puts("OK: ondas/votos, economia, armas, variantes, resgate, tentaculo, infeccao e vacina.");
}
