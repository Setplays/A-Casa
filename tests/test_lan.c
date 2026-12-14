#include "lan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static Lan host, guest;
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
        lan_poll(&host,&a,&wa,&ea,dt);
        lan_host_step(&host,&a,&wa,&ea,&keys,dt);
    }
}

static void test_rescue(void) {
    ea.wave.enabled=0;
    ea.spawning=0;
    for(int j=0;j<MAX_ZOMBIES;j++) ea.zombies[j].state=Z_UNUSED;
    a.x=6; a.z=8; host.remote.x=6; host.remote.z=9.3f;
    host.guest.health=0; host.guest.grab.state=GRAB_DEAD;
    host.remote.torn=1;

    /* Uma parede curta entre os jogadores bloqueia as duas acoes. */
    int wall=wa.box_count++;
    wa.boxes[wall]=(Box){.x=6,.z=8.65f,.sx=1,.sz=.16f,.solid=1};
    keys.actions=LAN_DRAG|LAN_REVIVE; tick(1);
    keys.actions=LAN_REVIVE; tick(370);
    assert(!host.drag_owner && !host.revive_progress && eb.health==0);
    wa.box_count--;

    keys.actions=LAN_DRAG; tick(1);
    keys.actions=0; keys.forward=1; tick(55);
    keys.forward=0; tick(20);
    assert(host.drag_owner==LAN_HOST && guest.drag_owner==LAN_HOST);
    assert(b.z<8.3f && fabsf(b.z-host.remote.z)<.03f);
    assert(fabsf(a.z-(8-2.5f*55/120))<.03f);

    /* O corpo permanece do outro lado quando o caminho deixa de estar livre. */
    float body_z=host.remote.z;
    wa.box_count++;
    wa.boxes[wall].z=(a.z+body_z)*.5f;
    tick(10);
    assert(!host.drag_owner && host.remote.z==body_z);
    wa.box_count--;

    keys.actions=LAN_REVIVE; tick(160);
    assert(host.revive_progress>1 && guest.revive_progress>1 && eb.health==0);
    keys.actions=0; tick(15);
    assert(!guest.drag_owner && !guest.revive_progress && eb.health==0);
    keys.actions=LAN_REVIVE; tick(350);
    assert(host.guest.health==0);
    tick(30); keys.actions=0;
    assert(host.guest.health==50 && eb.health==50 && eb.grab.state==GRAB_NONE);
    assert(!b.torn && b.weapon==RIFLE && b.wallet==1000);

    /* O convidado pode arrastar e reanimar o anfitriao pelo protocolo. */
    ea.health=0; ea.grab.state=GRAB_DEAD; a.wallet=42;
    guest.outgoing.actions=LAN_DRAG; tick(15);
    assert(guest.drag_owner==LAN_GUEST);
    guest.outgoing.actions=LAN_DRAG; tick(15);
    assert(!guest.drag_owner);
    guest_holds_revive=1; tick(380); guest_holds_revive=0;
    assert(ea.health==50 && ea.grab.state==GRAB_NONE && guest.remote_health==50);
    assert(a.wallet==42);

    ea.health=host.guest.health=0;
    keys.actions=LAN_REVIVE; guest_holds_revive=1; tick(380);
    keys.actions=0; guest_holds_revive=0;
    assert(!ea.health && !eb.health && !guest.fallen_player);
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
    assert(fabsf(b.x-1.4f)<.01f && guest.remote.x==a.x);

    guest.outgoing.forward=1;
    tick(48);
    guest.outgoing.forward=0;
    tick(16);
    assert(b.z<7 && fabsf(b.z-host.remote.z)<.10f);

    Zombie *z=&ea.zombies[0];
    z->state=Z_WALKING; z->z=host.remote.z-3; z->x=host.remote.x;
    guest.outgoing.actions=LAN_FIRE;
    tick(25);
    assert(b.magazine==11 && a.magazine==12 && ea.kills==1 && eb.kills==1);
    guest.outgoing.actions=LAN_RELOAD;
    tick(220);
    assert(b.magazine==12 && b.reserve==47);

    /* O convidado abre a porta e ambos recebem o mesmo estado. */
    host.remote.x=0; host.remote.z=4.7f;
    guest.outgoing.interact=1;
    tick(95);
    assert(wa.houses[0].door>.99f && wb.houses[0].door>.99f);

    /* O QTE do convidado progride sem capturar o anfitriao. */
    host.remote.x=6; host.remote.z=8;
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
    host.remote.wallet=1000; tick(15);
    assert(eb.wave.rest>58 && eb.wave.players==2 && b.wallet==1000);
    guest.outgoing.buy=RIFLE+1; tick(15);
    assert(b.weapon==RIFLE && b.wallet==300 && a.weapon==PISTOL);
    guest.outgoing.actions=LAN_VOTE; tick(15);
    assert(eb.wave.votes==2 && eb.wave.rest>0);
    keys.actions=LAN_VOTE; tick(1); keys.actions=0; tick(15);
    assert(ea.wave.number==2 && eb.wave.number==2 && !eb.wave.rest);
    guest.outgoing.buy=SHOTGUN+1; host.remote.wallet=1000; tick(15);
    assert(b.wallet==1000 && b.weapon==RIFLE);
    test_rescue();
    lan_close(&guest); lan_close(&host);
    puts("OK: TCP local, reconexao, movimento, tiro, recarga, portas, QTE, loja, votacao, arraste e reanimacao nos dois sentidos.");
}
