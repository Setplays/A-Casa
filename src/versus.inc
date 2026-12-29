/* O host valida as escolhas. Conectado e participando sao estados distintos. */
int playing_slot(const Lan *l,int i) {
    const LanMember *m=&l->members[i];
    return m->active && (!l->versus || m->side==SIDE_BLUE || m->side==SIDE_RED);
}
int side_count(const Lan *l,int side) {
    int n=0;
    for(int i=0;i<LAN_PLAYERS;i++) n+=l->members[i].active && l->members[i].side==side;
    return n;
}
int versus_live(const Lan *l) {
    return side_count(l,SIDE_BLUE)>0 && side_count(l,SIDE_RED)>0;
}
static void deploy(Lan *l,Enemies *e,int slot,int side) {
    LanMember *m=&l->members[slot];
    unsigned used=0;
    for(int i=0;i<LAN_PLAYERS;i++) if(i!=slot && l->members[i].active && l->members[i].side==side)
        used|=1u<<l->members[i].lane;
    int lane=0;
    while(lane<TEAM_CAP && (used&(1u<<lane))) lane++;
    if(lane==TEAM_CAP) return;
    int keep=m->game.owned==(1<<WEAPONS)-1, belt[WEAPONS];
    memcpy(belt,m->game.belt,sizeof belt);
    init_member(m,slot);
    m->active=1; m->side=side; m->lane=lane; m->shield=2;
    Game *g=&m->game;
    g->slot=slot;
    int sign=lane%2?1:-1;
    g->x=side==SIDE_BLUE?-24:24; g->z=sign*(3.f+4.f*(lane/2));
    g->yaw=side==SIDE_BLUE?-sign*12:180+sign*12;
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
static void reserve_slot(Lan *l,Enemies *e,int i,int side) {
    LanMember *m=&l->members[i];
    m->side=side; m->respawn=m->shield=0;
    m->player=(LanPlayer){.health=100,.grab={.owner=-1}};
    m->game.fallen=m->game.special=m->game.hooked=0;
    l->peers[i].incoming=(LanInput){0};
    e->zombies[MAX_ZOMBIES+i]=(Zombie){0};
}
void versus_start(Lan *l,Game *host,World *w,Enemies *e) {
    enemies_init(e,(unsigned)time(NULL));
    world_load(w,MAP_YARD);
    int restart=l->versus;
    l->versus=1; l->score[0]=l->score[1]=l->winner=0;
    l->match_epoch++;
    l->members[0].active=1;
    if(!restart) l->members[0].game=*host;
    for(int i=0;i<LAN_PLAYERS;i++) if(l->members[i].active) {
        if(restart && playing_slot(l,i)) deploy(l,e,i,l->members[i].side);
        else reserve_slot(l,e,i,restart?l->members[i].side:SIDE_PENDING);
        l->members[i].change_delay=0;
    }
    *host=l->members[0].game;
}
static void choose_sides(Lan *l,Enemies *e,LanInput input[],float dt) {
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *m=&l->members[i];
        if(!m->active) continue;
        m->change_delay=fmaxf(0,m->change_delay-dt);
        unsigned choice=input[i].choose;
        if(!choice || choice>SIDE_WATCH || (int)choice==m->side || m->change_delay>0) continue;
        if(choice!=SIDE_WATCH && side_count(l,(int)choice)>=TEAM_CAP) continue;
        int previous=m->side;
        if(choice==SIDE_WATCH) reserve_slot(l,e,i,SIDE_WATCH);
        else deploy(l,e,i,(int)choice);
        /* Evita recuperar vida repetidamente trocando de equipe. */
        m->change_delay=previous==SIDE_PENDING && choice==SIDE_WATCH?0:5;
        input[i]=(LanInput){.yaw=m->game.yaw};
    }
}
static void versus_tick(Lan *l,World *w,Enemies *e,LanInput input[],float dt) {
    choose_sides(l,e,input,dt);
    int live=versus_live(l);
    if(l->winner) { enemies_update_team(e,w,NULL,0,dt); return; }
    Combatant all[LAN_PLAYERS];
    int count=0;
    for(int i=0;i<LAN_PLAYERS;i++) {
        LanMember *m=&l->members[i];
        if(!playing_slot(l,i)) continue;
        if(m->respawn>0) {
            m->respawn-=dt;
            if(m->respawn>0) continue;
            deploy(l,e,i,m->side);
            input[i]=(LanInput){.yaw=m->game.yaw};
        }
        if(live) m->shield=fmaxf(0,m->shield-dt);
        m->player.feedback=fmaxf(0,m->player.feedback-dt);
        m->player.hurt=fmaxf(0,m->player.hurt-dt);
        all[count++]=(Combatant){&m->game,&m->player.grab,&m->player.health,&m->player.hurt};
    }
    if(!live) {
        for(int i=0;i<LAN_PLAYERS;i++) if(playing_slot(l,i))
            game_arrange(&l->members[i].game,w,input[i].arrange);
        return;
    }
    for(int i=0;i<LAN_PLAYERS && !l->winner;i++) {
        LanMember *m=&l->members[i];
        if(!playing_slot(l,i) || m->player.health<=0) continue;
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
