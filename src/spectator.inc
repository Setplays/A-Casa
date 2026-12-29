/* Camera local. O anfitriao descarta os comandos de combate de observadores. */
static int requested_side,follow=-1;
static float watch_yaw,watch_pitch;
static int watching(void) {
    return lan.versus && !playing_slot(&lan,lan.slot);
}
static void team_menu(void) {
    requested_side=0; screen=TEAMS; capture(0);
}
static void request_side(int side) {
    LanMember *me=&lan.members[lan.slot];
    if(side==me->side) { screen=PLAY; capture(1); return; }
    if(me->change_delay>0 || (side!=SIDE_WATCH && side_count(&lan,side)>=TEAM_CAP)) return;
    requested_side=side;
    (lan.role==LAN_HOST?&local_input:&lan.outgoing)->choose=side;
}
static void confirm_side(void) {
    if(screen!=TEAMS || !requested_side) return;
    if(lan.members[lan.slot].side==requested_side) {
        follow=-1; watch_yaw=watch_pitch=0;
        requested_side=0; screen=PLAY; capture(1);
    } else if(requested_side!=SIDE_WATCH && side_count(&lan,requested_side)>=TEAM_CAP)
        requested_side=0;
}
static int watchable(int i) {
    return i>=0 && playing_slot(&lan,i) && lan.members[i].player.health>0;
}
static void cycle_view(int delta) {
    int start=follow>=0?follow:delta>0?LAN_PLAYERS-1:0;
    follow=-1; watch_yaw=watch_pitch=0;
    for(int k=1;k<=LAN_PLAYERS;k++) {
        int i=(start+LAN_PLAYERS+delta*k)%LAN_PLAYERS;
        if(watchable(i)) { follow=i; break; }
    }
}
static PlayerView watch_view(void) {
    if(follow>=0 && !watchable(follow)) cycle_view(1);
    if(follow<0) return (PlayerView){0,31,15,-90+watch_yaw,clampf(-64+watch_pitch,-89,-10),0};
    LanPose m=lan_view_member(&lan,follow);
    float yaw=m.yaw+watch_yaw, pitch=clampf(-14+watch_pitch,-78,60);
    float a=yaw*PI/180,b=pitch*PI/180;
    float back[]={-cosf(a)*cosf(b),-sinf(b),-sinf(a)*cosf(b)};
    float focus[]={m.x,m.y-.5f*lan.members[follow].game.crouch,m.z};
    float dist=fmaxf(.05f,world_ray(&world,focus,back,4.5f)-.18f);
    return (PlayerView){focus[0]+dist*back[0],focus[1]+dist*back[1],focus[2]+dist*back[2],yaw,pitch,0};
}
static void watch_hud(void) {
    char msg[120]; int x=width/2;
    rect(x-178,height-48,356,33,.03f,.05f,.08f);
    rect(x-178,height-48,178,3,.1f,.55f,1); rect(x,height-48,178,3,1,.19f,.1f);
    glColor3f(1,.93f,.71f);
    snprintf(msg,sizeof msg,"AZUL  %02d    /    %02d  VERMELHO",lan.score[0],lan.score[1]);
    text(x-4*(int)strlen(msg),height-36,msg);
    rect(0,0,width,66,.03f,.05f,.08f);
    if(lan.winner) snprintf(msg,sizeof msg,"VITORIA %s",lan.winner==1?"AZUL":"VERMELHA");
    else if(follow<0) snprintf(msg,sizeof msg,"ESPECTADOR   /   PATIO 07   /   VISTA GERAL");
    else snprintf(msg,sizeof msg,"ESPECTADOR   /   J%d   /   %s   /   VIDA %d",follow+1,
        lan.members[follow].side==1?"AZUL":"VERMELHO",lan.members[follow].player.health);
    text(x-4*(int)strlen(msg),40,msg);
    glColor3f(.75f,.87f,.93f);
    text(x-244,15,"Mouse 1/2: trocar jogador    Espaco: vista geral    M: equipes");
}
