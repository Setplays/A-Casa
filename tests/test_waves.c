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
static void test_expedition(void) {
    Game players[2]; World map;
    for(int i=0;i<2;i++) game_init(&players[i]);
    Game *team[]={&players[0],&players[1]};
    world_load(&map,MAP_CITY);
    enemies_init(&e,13); wave_start(&e);
    e.wave.number=10; e.wave.pending=0;
    wave_tick(&e,&map,team,2,0,.01f);
    assert(players[0].wallet==100 && players[1].wallet==100);
    wave_tick(&e,&map,team,2,3,.01f);
    assert(e.wave.rest>59 && players[0].wallet==100 && e.campaign.phase==ROUTE_PLAY);
    for(int i=0;i<map.supply_count;i++) {
        players[0].x=map.supplies[i].x; players[0].z=map.supplies[i].z;
        assert(!world_blocked(&map,players[0].x,players[0].z,.38f));
        campaign_update(&e,&map,team,2,.01f);
        campaign_update(&e,&map,team,2,.01f);
    }
    assert(e.campaign.food==18 && e.campaign.water==14);
    wave_tick(&e,&map,team,2,0,.01f);
    assert(e.campaign.phase==ROUTE_VOTE);
    assert(campaign_vote(&e,(unsigned[]){2,1,0,0},3,.01f)==MAP_BASE);
    e.campaign=(Campaign){0}; e.wave.rest=.001f;
    wave_tick(&e,&map,team,2,0,.01f);
    assert(e.campaign.phase==ROUTE_FAILED && !e.spawning);

    world_load(&map,MAP_FOREST); enemies_init(&e,13); wave_start(&e);
    game_init(&players[0]); players[1]=players[0];
    for(int round=1;round<=5;round++) {
        e.wave.number=round;
        campaign_update(&e,&map,team,2,.01f);
        assert(e.campaign.deer_alive);
        /* Move a mira a uma clareira para exercitar a resolucao real do tiro. */
        players[0].x=0; players[0].z=8; players[0].yaw=-90; players[0].pitch=-12;
        players[0].shot_left=0; e.campaign.deer_x=0; e.campaign.deer_z=4;
        assert(enemies_fire(&e,&players[0],&map)==HIT_BODY);
        assert(e.impact_cursor==(unsigned)round);
        campaign_update(&e,&map,team,2,.01f);
        assert(!e.campaign.deer_alive && e.campaign.hunted==round);
    }
    e.wave.pending=0; e.wave.rest=1;
    wave_tick(&e,&map,team,2,0,.01f);
    assert(e.campaign.phase==ROUTE_VOTE);

    world_load(&map,MAP_MANSION); enemies_init(&e,13); wave_start(&e);
    game_init(&players[0]); players[0].z=1;
    for(int i=0;i<225;i++) game_move(&players[0],&map,1.f/120,1,0,0);
    assert(players[0].y>4.65f && players[0].z<-5.5f);
    assert(world_ray(&map,(float[]){.65f,4.4f,5},(float[]){0,0,1},10)>8);
    players[0].wallet=450; e.wave.rest=20;
    for(int i=0;i<TRAP_COUNT;i++) {
        assert(campaign_buy_trap(&e,&players[0],&map,i));
        assert(!campaign_buy_trap(&e,&players[0],&map,i));
    }
    assert(players[0].wallet==150);
    e.wave.rest=0;
    for(int i=0;i<TRAP_COUNT;i++) {
        e.zombies[i]=(Zombie){.state=Z_WALKING,.x=trap_sites[i][0],.z=trap_sites[i][1]};
    }
    campaign_update(&e,&map,team,2,.01f);
    assert(e.zombies[0].state==Z_DEAD && e.zombies[1].stun>0 && e.zombies[2].state==Z_DEAD);

    world_load(&map,MAP_BASE); enemies_init(&e,13);
    game_init(&players[0]);
    enemies_rebuild_nav(&e,&map,&players[0]);
    assert(enemies_spawn_at(&e,&map,&players[0],0,-8));
    assert(e.zombies[0].kind>=VIRAL && e.zombies[0].kind<=INFECTIOUS);
}

static void test_ammo_drop(void) {
    enemies_init(&e,17);
    Game shooter; game_init(&shooter);
    int drops=0;
    for(int i=0;i<10000;i++) {
        e.zombies[0]=(Zombie){.state=Z_WALKING,.x=shooter.x,.z=shooter.z};
        assert(zombie_damage(&e,0,HIT_HEAD));
        if(e.loot[0].ammo) {
            assert(e.loot[0].ammo==12);
            drops++;
            loot_collect(&e,&shooter);
            assert(!e.loot[0].ammo);
        }
    }
    assert(drops>=70 && drops<=130 && shooter.reserve==48+12*drops);
}

static void test_city_rooftops(void) {
    World city; world_load(&city,MAP_CITY);
    assert(city.building_count==MAX_BUILDINGS);
    unsigned kinds=0;
    Game player;
    for(int i=0;i<city.building_count;i++) {
        const Building *b=&city.buildings[i];
        kinds|=1u<<b->kind;
        game_init(&player); player.x=b->x; player.z=b->z+4.82f;
        for(int j=0;j<42;j++) game_move(&player,&city,1.f/120,1,0,0);
        assert(player.z<b->z+3.2f);
        for(int j=0;j<57;j++) game_move(&player,&city,1.f/120,0,1,0);
        for(int j=0;j<168;j++) game_move(&player,&city,1.f/120,1,0,0);
        assert(player.y>b->height+1.67f && player.grounded);
    }
    /* Parar logo depois do beiral: as fachadas nao seguram o jogador no ar. */
    const float direction[4][2]={{1,0},{0,1},{-1,0},{0,-1}};
    for(int i=0;i<city.building_count;i++) for(int side=0;side<4;side++) {
        const Building *b=&city.buildings[i];
        float x=direction[side][0],z=direction[side][1];
        game_init(&player);
        player.x=b->x+x*3.7f; player.z=b->z+z*3.7f;
        player.y=b->height+EYE_HEIGHT;
        player.yaw=atan2f(z,x)*180/PI;
        for(int j=0;j<22;j++) game_move(&player,&city,1.f/120,1,0,0);
        assert(!player.grounded);
        for(int j=0;j<160;j++) game_move(&player,&city,1.f/120,0,0,0);
        assert(player.grounded && fabsf(player.y-EYE_HEIGHT)<.02f);
        for(int j=0;j<10;j++) game_move(&player,&city,1.f/120,1,0,0);
        assert(hypotf(player.x-b->x,player.z-b->z)>5);
    }
    assert(kinds==15);
    const Building *b=&city.buildings[0];
    game_init(&player); player.x=b->x-.7f; player.z=b->z;
    player.y=b->height+EYE_HEIGHT;
    enemies_init(&e,17);
    e.zombies[0]=(Zombie){.state=Z_WALKING,.x=b->x-4.55f,.z=b->z};
    for(int i=0;i<400;i++) enemies_update(&e,&city,&player,1.f/120);
    assert(e.zombies[0].elevation>=b->height-.10f);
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
    z=target(INFECTIOUS); e.random_state=1000; a.z=.95f;
    enemies_update(&e,&w,&a,.01f); assert(a.infected && e.health==100 && !grapple_busy(&e));
    a.infection_clock=2; b.z=1.1f;
    assert(infection_tick(&e,&a,&b,&w,0,.01f) && infection_warning(&a) && !a.frenzy);
    a.infection_clock=0;
    assert(infection_tick(&e,&a,&b,&w,0,.01f) && !b.infected && a.episodes==1);
    assert(infection_tick(&e,&a,&b,&w,8,.01f));
    assert(!infection_tick(&e,&a,&b,&w,1,.01f));
    a.infection_clock=0; assert(infection_tick(&e,&a,&b,&w,9,.01f) && a.episodes==2);
    e.loot[0]=(Loot){.x=a.x,.z=a.z,.cash=3,.vaccine=1}; loot_collect(&e,&a);
    assert(!a.infected && !a.frenzy && a.wallet==3 && !e.loot[0].vaccine);
    z=target(VIRAL); wave_start(&e);
    zombie_damage(&e,0,HIT_HEAD); zombie_damage(&e,0,HIT_HEAD); zombie_damage(&e,0,HIT_HEAD);
    assert(e.loot[0].cash==3);
    e.wave.pending=0; wave_tick(&e,&w,(Game *[]){&a,&b},2,0,.01f); assert(e.wave.rest==60);
    wave_tick(&e,&w,(Game *[]){&a,&b},2,1,.01f); assert(e.wave.votes==1 && e.wave.number==1);
    wave_tick(&e,&w,(Game *[]){&a,&b},2,2,.01f); assert(e.wave.rest==0 && e.wave.number==2 && e.wave.pending==12);
    assert(weapons[PISTOL].ammo_price==25 && weapons[SHOTGUN].ammo_price==40);
    assert(weapons[RIFLE].ammo_price==50 && weapons[SNIPER].ammo_price==150);
    assert(weapons[PISTOL].price==0 && weapons[SHOTGUN].price==250 && weapons[RIFLE].price==350);
    a.wallet=1800; assert(game_buy(&a,SNIPER) && a.wallet==1200 && a.weapon==SNIPER);
    assert(game_buy(&a,WEAPONS+SNIPER) && a.wallet==1050);
    assert(!game_buy(&a,SNIPER)); assert(game_equip(&a,PISTOL) && a.magazine==12);
    test_expedition();
    test_ammo_drop();
    test_city_rooftops();
    puts("OK: ondas/votos, economia, armas, variantes, resgate, tentaculo, infeccao e vacina.");
}
