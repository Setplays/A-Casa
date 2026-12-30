#include "lan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static Lan host, guest, extra[LAN_PLAYERS-1];
static Game extra_game[LAN_PLAYERS-1];
static World extra_world[LAN_PLAYERS-1];
static Enemies extra_enemies[LAN_PLAYERS-1];
static int extra_holds_revive[LAN_PLAYERS-1];
static Game a, b;
static World wa, wb;
static Enemies ea, eb;
static LanInput keys={.yaw=-90};
static int guest_holds_revive;

static void tick(int n) {
    for(int j=0;j<n;j++) {
        const float dt=1.0f/120;
        if(guest_holds_revive) guest.outgoing.actions|=LAN_REVIVE;
        lan_poll(&guest,&b,&wb,&eb,dt);
        for(int i=0;i<LAN_PLAYERS-1;i++) {
            if(extra_holds_revive[i]) extra[i].outgoing.actions|=LAN_REVIVE;
            lan_poll(&extra[i],&extra_game[i],&extra_world[i],&extra_enemies[i],dt);
        }
        lan_poll(&host,&a,&wa,&ea,dt);
        lan_host_step(&host,&a,&wa,&ea,&keys,dt);
    }
}

static void test_rescue(void) {
    ea.wave.enabled=0;
    ea.spawning=0;
    for(int j=0;j<MAX_ZOMBIES;j++) ea.zombies[j].state=Z_UNUSED;
    a.x=6; a.z=8; host.members[1].game.x=6; host.members[1].game.z=9.3f;
    host.members[1].player.health=0; host.members[1].player.grab.state=GRAB_DEAD;
    host.members[1].game.torn=1;

    /* Uma parede curta entre os jogadores bloqueia as duas acoes. */
    int wall=wa.box_count++;
    wa.boxes[wall]=(Box){.x=6,.z=8.65f,.sx=1,.sz=.16f,.solid=1};
    keys.actions=LAN_DRAG|LAN_REVIVE; tick(1);
    keys.actions=LAN_REVIVE; tick(370);
    assert(!host.members[1].drag_owner && !host.members[1].revive_progress && eb.health==0);
    assert(eb.zombies[MAX_ZOMBIES+1].state==Z_DEAD && eb.zombies[MAX_ZOMBIES+1].ragdoll==1);
    assert(eb.zombies[MAX_ZOMBIES+1].detached);
    wa.box_count--;

    keys.actions=LAN_DRAG; tick(1);
    keys.actions=0; keys.forward=1; tick(55);
    keys.forward=0; tick(20);
    assert(host.members[1].drag_owner==1 && guest.members[1].drag_owner==1);
    assert(b.z<8.3f && fabsf(b.z-host.members[1].game.z)<.03f);
    assert(fabsf(a.z-(8-2.5f*55/120))<.03f);

    /* O corpo permanece do outro lado quando o caminho deixa de estar livre. */
    float body_z=host.members[1].game.z;
    wa.box_count++;
    wa.boxes[wall].z=(a.z+body_z)*.5f;
    tick(10);
    assert(!host.members[1].drag_owner && host.members[1].game.z==body_z);
    wa.box_count--;

    keys.actions=LAN_REVIVE; tick(160);
    assert(host.members[1].revive_progress>1 && guest.members[1].revive_progress>1 && eb.health==0);
    keys.actions=0; tick(15);
    assert(!guest.members[1].drag_owner && !guest.members[1].revive_progress && eb.health==0);
    keys.actions=LAN_REVIVE; tick(350);
    assert(host.members[1].player.health==0);
    tick(30); keys.actions=0;
    assert(host.members[1].player.health==50 && eb.health==50 && eb.grab.state==GRAB_NONE);
    assert(!b.torn && b.weapon==RIFLE && b.wallet==1000);

    /* O convidado pode arrastar e reanimar o anfitriao pelo protocolo. */
    ea.health=0; ea.grab.state=GRAB_DEAD; a.wallet=42;
    guest.outgoing.actions=LAN_DRAG; tick(15);
    assert(guest.members[0].drag_owner==2);
    guest.outgoing.actions=LAN_DRAG; tick(15);
    assert(!guest.members[0].drag_owner);
    guest_holds_revive=1; tick(380); guest_holds_revive=0;
    assert(ea.health==50 && ea.grab.state==GRAB_NONE && guest.members[0].player.health==50);
    assert(a.wallet==42);

    ea.health=host.members[1].player.health=0;
    keys.actions=LAN_REVIVE; guest_holds_revive=1; tick(380);
    keys.actions=0; guest_holds_revive=0;
    assert(!ea.health && !eb.health && !guest.members[0].reviver && !guest.members[1].reviver);
}

static void connect_extra(int i) {
    game_init(&extra_game[i]);
    world_init(&extra_world[i]);
    enemies_init(&extra_enemies[i],7);
    assert(lan_start(&extra[i],LAN_GUEST,"127.0.0.1",LAN_PORT+1));
    extra[i].outgoing.yaw=-90;
    tick(40);
}

static void test_four_players(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    connect_extra(0); connect_extra(1);
    assert(guest.slot==1 && extra[0].slot==2 && extra[1].slot==3);
    assert(strstr(host.status,"4/16") && strstr(extra[1].status,"4/16"));
    for(int i=0;i<4;i++)
        assert(extra[1].members[i].active && extra[1].members[i].player.health==100);
    extra[1].outgoing.side=1; tick(48);
    extra[1].outgoing.side=0; tick(15);
    assert(extra_game[1].x>5 && fabsf(guest.members[3].game.x-extra_game[1].x)<.05f);
    assert(fabsf(guest.members[2].game.x-2.8f)<.01f);

    wave_start(&ea); ea.wave.pending=0; tick(15);
    keys.actions=LAN_VOTE; tick(1); keys.actions=0;
    guest.outgoing.actions=LAN_VOTE; extra[0].outgoing.actions=LAN_VOTE; tick(20);
    assert(ea.wave.players==4 && ea.wave.votes==7 && ea.wave.rest>0);
    extra[1].outgoing.actions=LAN_VOTE; tick(20);
    assert(ea.wave.number==2 && ea.wave.pending==18 && extra_enemies[0].wave.rest==0);

    ea.spawning=0; ea.wave.enabled=0;
    a.x=6; a.z=8;
    for(int i=1;i<LAN_PLAYERS;i++) host.members[i].game.z=8;
    host.members[1].game.x=6.8f; host.members[2].game.x=9; host.members[3].game.x=10;
    /* A camera baixa antes do surto. Correr e agarrar so comecam ao fim do aviso. */
    a.x=4; a.infected=1; a.infection_clock=2;
    int bullets=a.magazine;
    keys.forward=1; keys.actions=LAN_FIRE;
    tick(120);
    assert(infection_warning(&a) && !a.frenzy && a.x==4 && a.magazine==bullets);
    assert(grapple_view(&ea,&a).pitch < -45 && infection_warning(&guest.members[0].game));
    assert(eb.grab.state==GRAB_NONE);
    keys.forward=0;
    tick(119);
    assert(infection_warning(&a) && !a.frenzy);
    tick(115);
    keys.actions=0;
    assert(a.frenzy && a.x>5 && a.magazine==bullets && eb.grab.state==GRAB_MASH);
    assert(eb.grab.attacker==1 && !b.infected);
    guest.outgoing.interact=QTE_TAPS;
    tick(130);
    assert(eb.grab.state==GRAB_NONE && !b.infected && eb.health==100);

    /* Se o terceiro jogador falhar no QTE, a mordida o infecta sem derruba-lo. */
    a.x=8.2f; a.z=8;
    tick(120);
    assert(extra_enemies[0].grab.state==GRAB_MASH && extra_enemies[0].grab.attacker==1);
    assert(!extra_game[0].infected);
    tick(540);
    assert(extra_game[0].infected && extra_enemies[0].health==100);
    keys.interact=9; tick(1); keys.interact=0; tick(20);
    assert(!a.frenzy && extra_enemies[1].grab.state==GRAB_NONE);
    a.x=6; a.z=8; a.infected=0;
    host.members[1].game.x=6.8f; host.members[2].game.x=9; host.members[3].game.x=10;

    /* Duas pessoas podem resgatar corpos diferentes no mesmo intervalo. */
    host.members[1].player.health=0;
    host.members[2].player.health=0;
    keys.actions=LAN_REVIVE; extra_holds_revive[1]=1;
    tick(150);
    assert(guest.members[1].revive_progress>1 && guest.members[2].revive_progress>1);
    assert(guest.members[1].reviver==1 && guest.members[2].reviver==4);
    tick(230);
    keys.actions=0; extra_holds_revive[1]=0;
    assert(eb.health==50 && extra_enemies[0].health==50);

    /* Solta o corpo ao desconectar e libera a vaga, sem herdar o voto da sessao anterior. */
    host.members[2].player.health=0;
    extra[1].outgoing.actions=LAN_DRAG; tick(15);
    assert(guest.members[2].drag_owner==4);
    ea.wave=(Wave){.enabled=1,.number=2,.rest=50,.votes=8};
    lan_close(&extra[1]); tick(15);
    assert(!guest.members[3].active && !guest.members[2].drag_owner);
    assert(ea.wave.players==3 && !ea.wave.votes && strstr(guest.status,"3/16"));
    connect_extra(1);
    assert(extra[1].slot==3 && strstr(extra[1].status,"4/16") && !ea.wave.votes);
    assert(extra_enemies[1].health==100 && extra_game[1].wallet==0);

    /* O convidado tambem agarra o anfitriao, e sair solta a vitima. */
    ea.wave.enabled=ea.spawning=0;
    a.x=6; a.z=8;
    host.members[1].game.x=10;
    host.members[3].game.x=6.9f; host.members[3].game.z=8;
    host.members[3].game.infected=1; host.members[3].game.infection_clock=0;
    tick(70);
    assert(ea.grab.state==GRAB_MASH && ea.grab.attacker==4);
    assert(extra[1].members[0].player.grab.attacker==4);
    lan_close(&extra[1]); tick(20);
    assert(ea.grab.state==GRAB_NONE && !a.infected);
    lan_close(&extra[0]);
}

static void test_delayed_network(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    ea.wave.enabled=ea.spawning=0; tick(30);
    assert(host.peers[1].length<1600);
    assert(host.ping[1] && guest.ping[1]);
    guest.peers[0].send_clock=0;
    float start_x=b.x;
    guest.outgoing.yaw=-90;
    guest.outgoing.side=1;
    /* Os comandos e as atualizacoes passam 180 ms em transito. */
    for(int i=0;i<22;i++) {
        lan_poll(&guest,&b,&wb,&eb,LAN_TICK);
        if(!i) assert(guest.peers[0].side==1 && guest.peers[0].sent==guest.peers[0].length);
        lan_host_step(&host,&a,&wa,&ea,&keys,LAN_TICK);
    }
    Game view=lan_view_game(&guest,&b,&wb);
    assert(view.x>start_x+.75f && fabsf(b.x-start_x)<.01f);
    assert(fabsf(host.members[1].game.x-start_x)<.01f);

    /* Entrega em rajadas irregulares. A presenca local continua fluida. */
    for(int i=0;i<100;i++) {
        float before=lan_view_game(&guest,&b,&wb).x;
        lan_poll(&guest,&b,&wb,&eb,LAN_TICK);
        if(i%15==0 || i%15==5) lan_poll(&host,&a,&wa,&ea,i%15==0?10*LAN_TICK:5*LAN_TICK);
        lan_host_step(&host,&a,&wa,&ea,&keys,LAN_TICK);
        view=lan_view_game(&guest,&b,&wb);
        assert(fabsf(view.x-before)<.25f);
    }
    guest.outgoing.side=0; tick(85);
    assert(fabsf(lan_view_game(&guest,&b,&wb).x-b.x)<.08f);

    float prior=a.x;
    a.x+=.75f;
    for(int i=0;i<24 && fabsf(guest.members[0].game.x-prior)<.1f;i++) tick(1);
    assert(guest.members[0].game.x==a.x);
    float blended=lan_view_member(&guest,0).x;
    assert(fabsf(blended-prior)<.08f);
    tick(2);
    assert(lan_view_member(&guest,0).x>blended && lan_view_member(&guest,0).x<a.x);
    tick(24);
    assert(fabsf(lan_view_member(&guest,0).x-a.x)<.02f);

    /* Deteccao de parede usa o mesmo movimento do anfitriao. */
    host.members[1].game.x=MAP_EDGE-PLAYER_RADIUS-.2f; tick(25);
    guest.outgoing.side=1;
    for(int i=0;i<22;i++) lan_poll(&guest,&b,&wb,&eb,LAN_TICK);
    assert(lan_view_game(&guest,&b,&wb).x<=MAP_EDGE-PLAYER_RADIUS+.01f);
    guest.outgoing.side=0;
}

static void test_route(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    wave_start(&ea);
    ea.wave.number=5; ea.wave.pending=0;
    tick(20);
    assert(eb.campaign.phase==ROUTE_VOTE);
    keys.actions=LAN_ROUTE_A; tick(1); keys.actions=0; tick(12);
    assert(guest.ready && wb.map==MAP_HOME && eb.campaign.route_votes[0]==1);
    guest.outgoing.actions=LAN_ROUTE_A; tick(20);
    assert(wa.map==MAP_CITY && wb.map==MAP_CITY && eb.wave.number==6);
    assert(eb.wave.entry && eb.wave.rest>28 && eb.campaign.phase==ROUTE_PLAY);
    assert(b.wallet==100 && a.wallet==100);
    host.members[1].game.x=wa.supplies[0].x;
    host.members[1].game.z=wa.supplies[0].z; tick(15);
    assert(eb.campaign.food==1 && eb.campaign.collected==1);
}

static void test_parallel_grabs(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    ea.wave.enabled=ea.spawning=0;
    a.x=6; a.z=8;
    host.members[1].game.x=14; host.members[1].game.z=6;
    ea.zombies[0]=(Zombie){.state=Z_WALKING,.x=6,.z=7};
    ea.zombies[1]=(Zombie){.state=Z_WALKING,.x=14,.z=5};
    ea.zombies[2]=(Zombie){.state=Z_WALKING,.x=6,.z=9};
    tick(75);
    assert(ea.grab.state==GRAB_MASH && eb.grab.state==GRAB_MASH);
    assert(grapple_count(&ea.grab)==2 && grapple_count(&guest.members[0].player.grab)==2);
    assert(eb.grab.owner==1 && grapple_taps_needed(&ea.grab)==16);
}

static void test_viral_prone_replication(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    ea.wave.enabled=ea.spawning=0;
    a.x=6; a.z=12;
    host.members[1].game.x=10; host.members[1].game.z=8;
    ea.zombies[0]=(Zombie){.state=Z_WALKING,.kind=VIRAL,.x=10,.z=4.7f};
    tick(25);
    assert(eb.zombies[0].leap>0);
    tick(106);
    assert(eb.grab.state==GRAB_MASH && eb.grab.prone && eb.zombies[0].mounted);
    assert(grapple_view(&eb,&b).y<.4f);
}
static void test_frenzy_damage(void) {
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    ea.wave.enabled=ea.spawning=0;
    a.x=0; a.z=12;
    host.members[1].game.x=0; host.members[1].game.z=8;
    host.members[1].player.grab.cooldown=4;
    keys.yaw=-90;
    keys.actions=LAN_FIRE; tick(1); keys.actions=0; tick(35);
    assert(eb.health==100 && a.magazine==11);

    host.members[1].game.infected=1;
    host.members[1].game.frenzy=1;
    host.members[1].game.z=8;
    wa.boxes[wa.box_count++]=(Box){.x=0,.y=1,.z=10,.sx=3,.sy=2.2f,.sz=.12f,.solid=1};
    keys.actions=LAN_FIRE; tick(1); keys.actions=0; tick(34);
    assert(eb.health==100 && a.magazine==10);
    wa.box_count--;

    for(int i=0;i<4;i++) {
        host.members[1].game.x=0; host.members[1].game.z=8;
        keys.actions=LAN_FIRE; tick(1); keys.actions=0; tick(31);
        assert(eb.health==(i==3?0:70-30*i));
        assert(eb.impact_cursor>0);
    }
    assert(!b.frenzy && b.infected);
}

static void reject_overflow(void) {
    connect_extra(14);
    assert(!extra[14].ready && strstr(extra[14].status,"sala cheia"));
    lan_close(&extra[14]);
}

static void test_capacity(void) {
    keys=(LanInput){.yaw=-90};
    game_init(&a); game_init(&b);
    world_init(&wa); world_init(&wb);
    enemies_init(&ea,1); enemies_init(&eb,2);
    wave_start(&ea); ea.wave.rest=60; ea.wave.pending=0; ea.spawning=0;
    assert(lan_start(&host,LAN_HOST,NULL,LAN_PORT+1));
    assert(lan_start(&guest,LAN_GUEST,"127.0.0.1",LAN_PORT+1));
    tick(40);
    for(int i=0;i<14;i++) connect_extra(i);
    const unsigned char *buf=host.peers[1].tx;
    size_t raw=8+((unsigned)buf[8]<<24)+((unsigned)buf[9]<<16)+((unsigned)buf[10]<<8)+buf[11];
    printf("Horda, 16 pessoas em preparacao: %zu -> %zu bytes por quadro.\n",raw,host.peers[1].length);
    assert(raw<=LAN_FRAME && host.peers[1].length<raw);
    assert(ea.wave.players==16 && extra[13].slot==15 && strstr(guest.status,"16/16"));
    for(int i=0;i<16;i++) {
        assert(extra[13].members[i].active);
        if(i) assert(host.ping[i]>0 && extra[13].ping[i]>0);
        for(int j=0;j<i;j++) {
            Game *x=&host.members[i].game,*y=&host.members[j].game;
            assert(hypotf(x->x-y->x,x->z-y->z)>.6f);
        }
    }
    reject_overflow();
    versus_start(&host,&a,&wa,&ea); tick(20);
    keys.choose=SIDE_BLUE; guest.outgoing.choose=SIDE_RED;
    for(int i=0;i<14;i++) extra[i].outgoing.choose=i==13?SIDE_WATCH:1+i%2;
    tick(1); keys.choose=0; tick(30);
    assert(side_count(&host,SIDE_BLUE)==8 && side_count(&host,SIDE_RED)==7);
    assert(extra[13].members[15].side==SIDE_WATCH);
    float z=host.members[15].game.z;
    extra[13].outgoing.choose=SIDE_BLUE; extra[13].outgoing.forward=1;
    extra[13].outgoing.actions=LAN_AUTO_FIRE; tick(30);
    assert(!playing_slot(&host,15) && host.members[15].game.z==z);
    extra[13].outgoing.forward=0; extra[13].outgoing.actions=0;
    extra[13].outgoing.choose=SIDE_RED; tick(30);
    assert(side_count(&guest,SIDE_RED)==8 && playing_slot(&host,15));
    for(int i=0;i<16;i++) {
        Game *g=&host.members[i].game;
        assert(!world_blocked(&wa,g->x,g->z,.32f));
    }
    reject_overflow();
    for(int i=0;i<14;i++) lan_close(&extra[i]);
    lan_close(&guest); lan_close(&host);
}

int main(void) {
    game_init(&a); game_init(&b);
    world_init(&wa); world_init(&wb);
    enemies_init(&ea,1); enemies_init(&eb,2);
    assert(lan_start(&host,LAN_HOST,NULL,LAN_PORT+1));
    assert(lan_start(&guest,LAN_GUEST,"127.0.0.1",LAN_PORT+1));
    guest.outgoing.yaw=-90;
    tick(100);
    assert(host.ready && guest.ready);
    assert(fabsf(b.x-1.4f)<.01f && guest.members[0].game.x==a.x);

    /* Voadora do anfitriao, estado do convidado e retorno ao controle. */
    a.x=7; a.z=12;
    host.members[1].game.x=7; host.members[1].game.z=8;
    keys.actions=LAN_SPRINT|LAN_JUMP; keys.forward=1; keys.interact=1;
    tick(1); keys.interact=0; keys.actions=LAN_SPRINT;
    tick(19);
    assert(a.flying_kick && host.members[1].game.fallen);
    assert(a.z<10.7f);
    keys.forward=0; keys.actions=0;
    tick(20);
    assert(b.fallen && eb.zombies[MAX_ZOMBIES+1].ragdoll==1 && eb.health==100);
    assert(b.z<6.6f && !guest.prediction.running);
    Zombie *air=&ea.zombies[MAX_ZOMBIES+1];
    for(int i=0;i<RAGDOLL_PARTS;i++) {
        air->rag_points[i].pos[1]+=5;
        air->rag_points[i].previous[1]+=5;
    }
    air->age=3.2f; tick(1);
    assert(air->ragdoll==1 && air->age==0);
    guest.outgoing.actions=LAN_FIRE; tick(15); assert(b.magazine==12);
    int getting_up=0;
    for(int j=0;j<460 && b.fallen;j++) { tick(1); getting_up|=b.fallen==2; }
    assert(getting_up && !b.fallen && eb.health==100);
    /* Chute do convidado no anfitriao. */
    a.x=7; a.z=9; host.members[1].game.x=7; host.members[1].game.z=11;
    guest.outgoing.interact=1; tick(40);
    assert(a.fallen && guest.members[0].game.fallen && eb.zombies[MAX_ZOMBIES].ragdoll);
    tick(480); assert(!a.fallen && !guest.members[0].game.fallen);
    game_init(&a); game_init(&host.members[1].game); host.members[1].game.x=1.4f;
    tick(20);
    guest.outgoing.forward=1;
    tick(48);
    guest.outgoing.forward=0;
    tick(16);
    assert(b.z<7 && fabsf(b.z-host.members[1].game.z)<.10f);

    Zombie *z=&ea.zombies[0];
    z->state=Z_WALKING; z->z=host.members[1].game.z-3; z->x=host.members[1].game.x;
    guest.outgoing.actions=LAN_FIRE;
    tick(25);
    assert(b.magazine==11 && a.magazine==12 && ea.kills==1 && eb.kills==1);
    assert((eb.zombies[0].wounds[0]&3)==1);
    assert(eb.impact_cursor>0 && eb.impacts[0].strength==1);
    guest.outgoing.actions=LAN_RELOAD;
    tick(220);
    assert(b.magazine==12 && b.reserve==47);

    /* E do convidado aplica impulso no anfitriao e replica as articulacoes. */
    Zombie *kicked=&ea.zombies[2];
    *kicked=(Zombie){.state=Z_WALKING,.x=host.members[1].game.x,
                     .z=host.members[1].game.z-1.55f};
    float before=kicked->z;
    ea.zombies[3]=(Zombie){.state=Z_WALKING,.x=kicked->x,.z=before-1.25f,.stun=2};
    guest.outgoing.interact=1;
    tick(32);
    assert(kicked->state==Z_RAGDOLL && eb.zombies[2].state==Z_RAGDOLL);
    assert(b.kick_left>0 && a.kick_left==0 && kicked->z<before-.25f);
    assert(fabsf(kicked->rag_points[2].pos[2]-eb.zombies[2].rag_points[2].pos[2])<.25f);
    assert(eb.zombies[2].rag_points[0].sy==.42f && b.kick_forward>1.f);
    assert(fabsf(eb.zombies[2].rag_points[9].sy-.38f)<.001f);
    assert(fabsf(eb.zombies[2].rag_points[9].pos[1]-kicked->rag_points[9].pos[1])<.19f);
    tick(45);
    assert(ea.zombies[3].state==Z_RAGDOLL && eb.zombies[3].state==Z_RAGDOLL);
    kicked->state=Z_UNUSED;
    ea.zombies[3].state=Z_UNUSED;

    /* O convidado abre a porta e ambos recebem o mesmo estado. */
    host.members[1].game.x=0; host.members[1].game.z=4.7f;
    guest.outgoing.interact=1;
    tick(95);
    assert(wa.houses[0].door>.99f && wb.houses[0].door>.99f);

    /* O QTE do convidado progride sem capturar o anfitriao. */
    host.members[1].game.x=6; host.members[1].game.z=8;
    z=&ea.zombies[1]; z->state=Z_WALKING; z->x=6; z->z=7;
    tick(65);
    assert(eb.grab.state==GRAB_MASH && ea.grab.state==GRAB_NONE);
    guest.outgoing.interact=QTE_TAPS;
    tick(170);
    assert(eb.grab.state==GRAB_NONE && eb.health==100 && ea.health==100);

    lan_close(&guest);
    lan_poll(&host,&a,&wa,&ea,.01f);
    assert(!host.ready);
    assert(lan_start(&guest,LAN_GUEST,"127.0.0.1",LAN_PORT+1));
    tick(100);
    assert(host.ready && guest.ready && b.magazine==12);
    wave_start(&ea);
    ea.wave.pending=0;
    for(int j=0;j<MAX_ZOMBIES;j++) ea.zombies[j].state=Z_UNUSED;
    host.members[1].game.wallet=1000; tick(15);
    assert(eb.wave.rest>58 && eb.wave.players==2 && b.wallet==1100);
    guest.outgoing.buy=RIFLE+1; tick(15);
    assert(b.weapon==RIFLE && b.wallet==750 && a.weapon==PISTOL);
    guest.outgoing.actions=LAN_VOTE; tick(15);
    assert(eb.wave.votes==2 && eb.wave.rest>0);
    keys.actions=LAN_VOTE; tick(1); keys.actions=0; tick(15);
    assert(ea.wave.number==2 && eb.wave.number==2 && !eb.wave.rest);
    guest.outgoing.buy=SHOTGUN+1; host.members[1].game.wallet=1000; tick(15);
    assert(b.wallet==1000 && b.weapon==RIFLE);
    test_rescue();
    test_four_players();
    keys.actions=LAN_RESET; tick(1); keys.actions=0;
    ea.wave.enabled=ea.spawning=0;
    wa.clock=77; tick(24);
    guest.outgoing.side=1;
    for(int i=0;i<28;i++) { guest.outgoing.actions=LAN_SPRINT; tick(1); }
    for(int i=0;i<24;i++) { guest.outgoing.actions=LAN_SPRINT|LAN_DUCK; tick(1); }
    assert(host.members[1].game.slide>0 && b.slide>0 && b.crouch>.6f);
    assert(fabsf(wa.clock-wb.clock)<.15f);
    guest.outgoing.side=0; guest.outgoing.actions=0;
    test_delayed_network();
    test_route();
    test_parallel_grabs();
    test_viral_prone_replication();
    test_frenzy_damage();
    keys=(LanInput){.actions=LAN_RESET,.yaw=-90}; tick(1); keys.actions=0; tick(16);
    ea.wave.enabled=ea.spawning=0;
    a.x=7; a.z=10; a.hybrid=H_SLIME;
    host.members[1].game.x=7; host.members[1].game.z=6;
    keys.actions=LAN_FISTS|LAN_ALT; tick(1); keys.actions=LAN_ALT; tick(25);
    assert(b.fallen && guest.members[0].game.fists && guest.members[0].game.special==1);
    assert(guest.members[0].game.hybrid==H_SLIME && guest.members[0].game.rope[9][2]>0);
    keys.actions=0; tick(14); assert(!guest.members[0].game.special && eb.health==100);
    world_hit(&wa,3,1,0,10,0,0,.1f,20);
    tick(20); assert(wa.damage_id && wb.damage_id==wa.damage_id);
    assert(!world_blocked(&wb,3,0,.12f));
    keys.actions=LAN_RESET; tick(1); keys.actions=0; tick(20);
    assert(!wb.damage_id && world_blocked(&wb,3,0,.12f));
    versus_start(&host,&a,&wa,&ea);
    keys=(LanInput){.choose=SIDE_BLUE}; guest.outgoing.choose=SIDE_RED; tick(1); keys.choose=0; tick(268);
    assert(guest.versus && wb.map==MAP_YARD && !ea.wave.enabled && !ea.spawning);
    assert(guest.members[1].side==2 && guest.members[0].side==1);
    assert(a.weapon==RIFLE && b.weapon==RIFLE);
    guest.outgoing.arrange=1+SNIPER*(WEAPONS+1); tick(20);
    assert(b.belt[0]==SNIPER+1 && b.belt[3]==PISTOL+1 && a.belt[0]==PISTOL+1);
    guest.outgoing.equip=1; tick(20); assert(b.weapon==SNIPER);
    guest.outgoing.arrange=1+SNIPER*(WEAPONS+1)+WEAPONS; tick(20);
    assert(!b.belt[0] && b.weapon!=SNIPER);
    guest.outgoing.equip=1; tick(10); assert(b.weapon!=SNIPER);
    a.x=-4; a.z=9; host.members[1].game.x=4; host.members[1].game.z=9;
    keys.actions=LAN_AUTO_FIRE; tick(20); keys.actions=0; tick(15);
    assert(host.score[0]==1 && guest.score[0]==1 && eb.health==0 && guest.members[1].respawn>0);
    Zombie *corpse=&ea.zombies[MAX_ZOMBIES+1];
    assert(corpse->state==Z_DEAD && corpse->ragdoll==1);
    assert(eb.zombies[MAX_ZOMBIES+1].state==Z_DEAD && eb.zombies[MAX_ZOMBIES+1].wound_count);
    float *skull=corpse->rag_points[0].pos;
    keys.yaw=atan2f(skull[2]-a.z,skull[0]-a.x)*180/PI;
    keys.pitch=atan2f(skull[1]-game_eye(&a),hypotf(skull[0]-a.x,skull[2]-a.z))*180/PI;
    keys.equip=4; keys.actions=LAN_FIRE; tick(1); keys=(LanInput){0}; tick(24);
    assert((corpse->detached&1u) && (eb.zombies[MAX_ZOMBIES+1].detached&1u));
    assert(guest.score[0]==1);
    tick(370); assert(eb.health==100 && b.x>20 && guest.members[1].shield>0);
    assert(!b.belt[0] && b.belt[3]==PISTOL+1 && eb.zombies[MAX_ZOMBIES+1].state==Z_UNUSED);
    keys.equip=3; tick(1); keys.equip=0;
    host.score[0]=VERSUS_LIMIT-1;
    tick(245);
    a.x=-4; a.z=9; host.members[1].game.x=4; host.members[1].game.z=9;
    keys.actions=LAN_AUTO_FIRE; tick(35);
    assert(guest.winner==1 && guest.score[0]==VERSUS_LIMIT);
    keys.actions=LAN_RESET; tick(1); keys.actions=0; tick(24);
    assert(guest.versus && !guest.winner && !guest.score[0] && wb.map==MAP_YARD);
    connect_extra(0); connect_extra(1); extra[0].outgoing.choose=SIDE_BLUE; extra[1].outgoing.choose=SIDE_RED; tick(270);
    assert(guest.members[2].side==1 && guest.members[3].side==2);
    assert(extra[0].versus && extra[1].versus);
    a.x=-4; a.z=9;
    host.members[2].game.x=0; host.members[2].game.z=9;
    host.members[1].game.x=4; host.members[1].game.z=9;
    keys.actions=LAN_AUTO_FIRE; tick(30); keys.actions=0; tick(20);
    assert(extra_enemies[0].health==100 && !extra_game[0].fallen && extra[1].score[0]==1);
    assert(eb.health==0 && guest.score[0]==1);
    lan_close(&extra[1]); tick(20); lan_close(&guest); tick(30);
    assert(extra[0].members[2].side==1 && host.members[2].side==1 && !versus_live(&host));
    lan_close(&extra[0]); lan_close(&host);
    test_capacity();
    puts("OK: TCP local, horda e Versus com 16 pessoas, limite, equipes, espectador e combate.");
}
