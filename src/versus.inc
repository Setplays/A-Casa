/* Only the host assigns sides, resolves damage and advances the score. */
static void deploy(Lan *l,Enemies *e,int slot,int side) {
    LanMember *m=&l->members[slot];
    int lane=-1;
    for(int i=0;i<LAN_PLAYERS;i++) if(i!=slot && l->members[i].active && l->members[i].side==side)
        lane=l->members[i].lane<0?1:-1;
    int keep=m->game.owned==(1<<WEAPONS)-1, belt[WEAPONS];
    memcpy(belt,m->game.belt,sizeof belt);
    init_member(m,slot);
    m->active=1; m->side=side; m->lane=lane; m->shield=2;
    Game *g=&m->game;
    g->slot=slot; g->x=side==1?-24:24; g->z=lane*3;
    g->yaw=side==1?-lane*12:180+lane*12;
    for(int k=1;k<WEAPONS;k++) {
        g->owned|=1<<k; g->clips[k]=weapons[k].capacity; g->stock[k]=weapons[k].pack*2;
    }
    for(int k=0;k<WEAPONS;k++) g->belt[k]=keep?belt[k]:k+1;
    int first=game_slot(g,RIFLE)>=0?RIFLE:-1;
    for(int k=0;k<WEAPONS && first<0;k++) if(g->belt[k]) first=g->belt[k]-1;
    if(first<0) g->fists=1;
    else game_equip(g,first);
    l->peers[slot].incoming=(LanInput){.yaw=g->yaw};
    e->zombies[MAX_ZOMBIES+slot]=(Zombie){0};
}
static void balance(Lan *l,Enemies *e) {
    int n[3]={0};
    for(int i=0;i<LAN_PLAYERS;i++) if(l->members[i].active) n[l->members[i].side]++;
    for(int i=0;i<LAN_PLAYERS;i++) if(l->members[i].active && !l->members[i].side) {
        int side=n[1]<=n[2]?1:2;
        deploy(l,e,i,side); n[side]++;
    }
    if(abs(n[1]-n[2])>1) for(int i=LAN_PLAYERS-1;i>0;i--) {
        int larger=n[1]>n[2]?1:2;
        if(l->members[i].active && l->members[i].side==larger) {
            deploy(l,e,i,3-larger); break;
        }
    }
}
void versus_start(Lan *l,Game *host,World *w,Enemies *e) {
    enemies_init(e,(unsigned)time(NULL));
    world_load(w,MAP_YARD);
    l->versus=1; l->score[0]=l->score[1]=l->winner=0;
    l->match_epoch++;
    l->members[0].active=1;
    for(int i=0;i<LAN_PLAYERS;i++) l->members[i].side=0;
    balance(l,e);
    *host=l->members[0].game;
}
static void versus_tick(Lan *l,World *w,Enemies *e,LanInput input[],float dt) {
    if(l->winner) { enemies_update_team(e,w,NULL,0,dt); return; }
    Combatant all[LAN_PLAYERS];
    int count=0;
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *m=&l->members[i];
        if(!m->active) continue;
        if(m->respawn>0) {
            m->respawn-=dt;
            if(m->respawn>0) continue;
            deploy(l,e,i,m->side);
            input[i]=(LanInput){.yaw=m->game.yaw};
        }
        if(l->ready) m->shield=fmaxf(0,m->shield-dt);
        m->player.feedback=fmaxf(0,m->player.feedback-dt);
        m->player.hurt=fmaxf(0,m->player.hurt-dt);
        all[count++]=(Combatant){&m->game,&m->player.grab,&m->player.health,&m->player.hurt};
    }
    if(!l->ready) {
        game_arrange(&l->members[0].game,w,input[0].arrange);
        return;
    }
    for(int i=0;i<LAN_PLAYERS && !l->winner;i++) {
        LanMember *m=&l->members[i];
        if(!m->active || m->player.health<=0) continue;
        Combatant targets[LAN_PLAYERS];
        int n=0;
        for(int k=0;k<count;k++) {
            LanMember *v=&l->members[all[k].game->slot];
            if(v->side!=m->side && v->shield<=0 && v->player.health>0) targets[n++]=all[k];
        }
        if(input[i].interact || (input[i].actions&(LAN_FIRE|LAN_AUTO_FIRE))) m->shield=0;
        use_player(e,m->player);
        player_step(e,w,&m->game,NULL,&input[i],dt,targets,n);
        m->player=player_state(e);
        for(int k=0;k<n;k++) if(*targets[k].health<=0) {
            int slot=targets[k].game->slot;
            LanMember *v=&l->members[slot];
            v->respawn=3;
            if(++l->score[m->side-1]>=VERSUS_LIMIT) l->winner=m->side;
        }
    }
    enemies_update_team(e,w,all,count,dt);
}
