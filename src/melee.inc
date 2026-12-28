/* Alvos de 0 a 31 sao inimigos. Os demais slots sao reservados aos aliados. */
static int melee_target(Enemies *e,const World *w,Game *g,Combatant team[],int count,
                        float reach,int allies,float cone) {
    float yaw=g->yaw*PI/180,fx=cosf(yaw),fz=sinf(yaw);
    int best=-1;
    float nearest=reach;
    for(int i=0;i<MAX_ZOMBIES+count;i++) {
        int id=i;
        float x,y,z;
        if(i<MAX_ZOMBIES) {
            Zombie *p=&e->zombies[i];
            if(!can_knock_down(p) || p->tethered) continue;
            x=p->x; z=p->z; y=zombie_height(p)+1.24f*zombie_size(p);
            if(p->ragdoll) y=p->rag_points[1].pos[1];
            else if(p->state==Z_CRAWLING) y=p->elevation+.45f;
        } else {
            if(!allies) break;
            Combatant *c=&team[i-MAX_ZOMBIES]; Game *p=c->game;
            if(p==g || *c->health<=0 || p->frenzy || infection_warning(p) || c->grab->state!=GRAB_NONE) continue;
            id=MAX_ZOMBIES+p->slot;
            if(e->zombies[id].tethered) continue;
            x=p->x; y=p->y-.44f; z=p->z;
            if(p->fallen) y=e->zombies[id].rag_points[1].pos[1];
        }
        float dx=x-g->x,dz=z-g->z,d=hypotf(dx,dz);
        float o[]={g->x,game_eye(g)-.25f,g->z},v[]={dx,y-o[1],dz};
        float len=unit3(v);
        if(d>nearest || len>reach+.38f || dx*fx+dz*fz<cone*d || fabsf(v[1]-sinf(g->pitch*PI/180))>.86f) continue;
        if(world_ray(w,o,v,len)<len-.03f) continue;
        best=id; nearest=d;
    }
    return best;
}
static void throw_target(Enemies *e,int id,Combatant team[],int count,float x,float z,float force) {
    Zombie *body=&e->zombies[id];
    if(id>=MAX_ZOMBIES) for(int j=0;j<count;j++) {
        Game *p=team[j].game;
        if(p->slot!=id-MAX_ZOMBIES) continue;
        if(!p->fallen) *body=(Zombie){.state=Z_WALKING,.x=p->x,.z=p->z,.yaw=90-p->yaw,.elevation=p->y-EYE_HEIGHT};
        p->fallen=1; p->kick_pending=p->sprint=p->running_jump=p->strike=0;
        p->slide=p->crouch=p->kick_left=p->run_pose=p->motion=p->vy=p->punch=0;
        *team[j].hurt=.19f;
    }
    knock_down(body,x,z,force);
}
static void tear(Enemies *e,int id,int part,float dx,float dz,int burst) {
    Zombie *z=&e->zombies[id];
    unsigned mask=1u<<part;
    if(part==5 || part==6) mask|=1u<<(part+2);
    if(z->detached&(1u<<part)) return;
    Zombie pose=*z;
    detach_parts(z,&pose,mask&~z->detached,dx,dz,5);
    if(!part && burst) z->burst_head=1;
    if(part==3 || part==4) z->crippled=1;
    float dir[]={dx,.4f,dz};
    for(int i=0;i<(burst?7:2);i++) blood_hit(e,z->rag_points[part].pos,dir,.045f*i,3);
}
static void punch_hit(Enemies *e,World *w,Game *g,Combatant team[],int count) {
    float yaw=g->yaw*PI/180,dx=cosf(yaw),dz=sinf(yaw);
    int heavy=g->hybrid==H_MUSCLE,upper=g->combo==3;
    int id=melee_target(e,w,g,team,count,2.3f,1,.64f);
    if(id<0) {
        float a=g->pitch*PI/180,o[]={g->x,game_eye(g)-.24f,g->z},d[]={dx*cosf(a),sinf(a),dz*cosf(a)};
        float dist=world_ray(w,o,d,2.1f);
        if(dist<2.1f) world_hit(w,o[0]+d[0]*dist,o[1]+d[1]*dist,o[2]+d[2]*dist,dx*8,2,dz*8,.05f,heavy?12:2);
        return;
    }
    Zombie *z=&e->zombies[id];
    throw_target(e,id,team,count,dx,dz,heavy?10:upper?5.2f:2.35f);
    z->balance=upper?.32f:.68f;
    if(upper) for(int k=0;k<3;k++) z->rag_points[k].previous[1]-=.038f;
    if(id>=MAX_ZOMBIES) {
        if(w->map==MAP_YARD) for(int j=0;j<count;j++) if(team[j].game->slot==id-MAX_ZOMBIES) {
            int damage=upper?45:25;
            *team[j].health=*team[j].health>damage?*team[j].health-damage:0;
            e->feedback=.4f; e->last_headshot=0;
        }
        return;
    }
    float dir[]={dx,0,dz};
    int head=upper || (heavy && g->pitch>=0);
    int part=head?0:1;
    blood_hit(e,z->rag_points[part].pos,dir,0,heavy?3:1);
    wound_level(z,part,20+32*(2+g->combo)+3*256,heavy?3:1);
    int dead=weapon_damage(e,id,head?HIT_HEAD:HIT_BODY,heavy?SNIPER:PISTOL,dir);
    if(heavy) {
        int arm=g->combo==2?6:5;
        if(z->detached&(1u<<arm)) arm=11-arm;
        tear(e,id,arm,dx,dz,0);
        if(dead && head) tear(e,id,0,dx,dz,1);
    }
}
static void release_power(Enemies *e,Game *g) {
    if(g->hooked) {
        Zombie *z=&e->zombies[g->hooked-1];
        if(z->tethered==g->slot+1) z->tethered=0;
    }
    g->hooked=g->special=0; g->cooldown=1.15f; g->ability=g->pulse=0;
}
/* Corda Verlet, com a mao e o peito como extremidades. */
static void swing(Enemies *e,World *w,Game *g,Zombie *z,float dt) {
    float a=g->yaw*PI/180,p=g->pitch*PI/180;
    float o[]={g->x,game_eye(g)-.25f,g->z},d[]={cosf(a)*cosf(p),sinf(p),sinf(a)*cosf(p)};
    float reach=world_ray(w,o,d,4.7f);
    RagdollPoint *chest=&z->rag_points[1];
    float goal[3];
    for(int k=0;k<3;k++) goal[k]=o[k]+d[k]*reach;
    goal[1]+=.20f*cosf(p)+1.65f*fminf(0,d[1]);
    float move[]={goal[0]-chest->pos[0],goal[1]-chest->pos[1],goal[2]-chest->pos[2]};
    float len=unit3(move);
    if(len>11) { release_power(e,g); return; }
    for(int j=0;j<RAGDOLL_PARTS;j++) if(!rag_detached(z,j)) {
        RagdollPoint *b=&z->rag_points[j];
        for(int k=0;k<3;k++) {
            float wanted=move[k]*fminf(24,len*10)*dt;
            float v=b->pos[k]-b->previous[k];
            b->previous[k]=b->pos[k]-v-(wanted-v)*fminf(1,dt*(j==1?42:19));
        }
    }
    o[0]-=.24f*sinf(a); o[2]+=.24f*cosf(a);
    for(int i=0;i<=9;i++) for(int k=0;k<3;k++) {
        float *x=&g->rope[i][k],last=*x;
        if(g->ability==0) *x=last=o[k]+(chest->pos[k]-o[k])*i/9;
        else *x+=(*x-g->prior[i][k])*.94f-(k==1?16*dt*dt:0);
        g->prior[i][k]=last;
    }
    float seg=hypotf(hypotf(o[0]-chest->pos[0],o[2]-chest->pos[2]),o[1]-chest->pos[1])*.115f;
    for(int n=0;n<7;n++) {
        memcpy(g->rope[0],o,sizeof o); memcpy(g->rope[9],chest->pos,sizeof o);
        for(int i=0;i<9;i++) {
            float *u=g->rope[i],*v=g->rope[i+1],delta[]={v[0]-u[0],v[1]-u[1],v[2]-u[2]};
            float error=(unit3(delta)-seg)*.5f;
            for(int k=0;k<3;k++) {
                if(i) u[k]+=delta[k]*error;
                if(i<8) v[k]-=delta[k]*error;
            }
        }
    }
    g->ability+=dt;
    if(g->hooked<=MAX_ZOMBIES && z->slam>5 && z->stun_hit<=0) {
        int id=g->hooked-1;
        z->stun_hit=.3f;
        blood_hit(e,chest->pos,d,0,3);
        int dead=weapon_damage(e,id,HIT_BODY,z->slam>12?RIFLE:PISTOL,d);
        if(z->slam>9) tear(e,id,dead?0:(z->detached&32?6:5),d[0],d[2],dead);
        if(dead) release_power(e,g);
    }
}
static void pounce(Enemies *e,World *w,Game *g,Zombie *z,float dt) {
    float a=z->yaw*PI/180;
    int giant=z->kind==MUSCLE;
    float tx=z->x-(giant?.53f:0)*sinf(a),tz=z->z-(giant?.53f:0)*cosf(a);
    float x=tx-g->x,zz=tz-g->z,d=hypotf(x,zz);
    g->ability+=dt;
    if(g->special==2) {
        float step=fminf(1,dt*17/fmaxf(.01f,d));
        float y=g->y+g->vy*dt;
        g->vy-=32*dt;
        y=fmaxf(y,EYE_HEIGHT+world_surface(w,g->x,g->z,g->y-EYE_HEIGHT+.12f));
        if(g->ability>.75f || world_player_blocked(w,g->x+x*step,y,g->z+zz*step,PLAYER_RADIUS)) {
            release_power(e,g); return;
        }
        g->x+=x*step; g->z+=zz*step; g->y=y;
        if(d>(giant?.23f:.8f)) return;
        g->special=3; g->ability=0; g->pulse=0;
        if(!giant) knock_down(z,cosf(g->yaw*PI/180),sinf(g->yaw*PI/180),1.3f);
    }
    float y=z->elevation+(giant?2.60f:1.43f);
    if(!world_player_blocked(w,g->x,y,g->z,PLAYER_RADIUS))
        g->y+=(y-g->y)*fminf(1,dt*15);
    g->vy=0;
    g->yaw=atan2f(z->z-g->z,z->x-g->x)*180/PI;
    g->pitch=giant?-34:-58;
    g->pulse-=dt;
    if(g->pulse<=0) {
        g->pulse=.19f;
        int id=g->hooked-1;
        float dir[]={sinf(a),0,cosf(a)};
        float neck[]={z->x,z->elevation+1.58f*zombie_size(z),z->z};
        blood_hit(e,giant?neck:z->rag_points[0].pos,dir,0,2);
        wound_level(z,1,16+6*32+(2+((int)(g->ability*8)%4))*256,2);
        int dead=weapon_damage(e,id,giant?HIT_HEAD:HIT_BODY,RIFLE,dir);
        if(!giant) tear(e,id,dead?0:5,dir[0],dir[2],0);
        if(dead || g->ability>1.55f) { release_power(e,g); g->pitch=-9; }
    }
}
void melee_update(Enemies *e,World *w,Game *g,Combatant team[],int count,float dt,int fire,int alt) {
    g->punch=fmaxf(0,g->punch-dt); g->chain=fmaxf(0,g->chain-dt);
    g->cooldown=fmaxf(0,g->cooldown-dt);
    int pressed=alt && !g->alternate;
    g->alternate=alt;
    if(!g->fists || g->fallen || e->health<=0 || grapple_busy(e) || g->frenzy || infection_warning(g)) {
        if(g->special) release_power(e,g);
        g->strike=0; g->punch=0; return;
    }
    if(!g->special && !g->cooldown && pressed && (g->hybrid==H_SLIME || g->hybrid==H_VIRAL)) {
        int slime=g->hybrid==H_SLIME;
        int id=melee_target(e,w,g,team,count,slime?9:8,slime,.91f);
        if(id>=0) {
            Zombie *z=&e->zombies[id];
            if(slime) throw_target(e,id,team,count,0,0,0);
            else { g->vy=7.1f; g->grounded=0; }
            z->tethered=g->slot+1;
            g->hooked=id+1; g->special=slime?1:2; g->ability=0;
            g->punch=0; g->strike=0;
        }
    }
    if(g->special) {
        Zombie *z=&e->zombies[g->hooked-1];
        if(z->state==Z_UNUSED || z->state==Z_DEAD || z->tethered!=g->slot+1 || (g->special==1 && !alt))
            release_power(e,g);
        else if(g->special==1) swing(e,w,g,z,dt);
        else pounce(e,w,g,z,dt);
        return;
    }
    if(fire && !g->punch && g->kick_left<.35f) {
        g->combo=g->chain?g->combo%3+1:1;
        g->chain=.95f; g->punch=.36f; g->strike=1;
    }
    if(g->strike && g->punch<=.22f) {
        g->strike=0;
        punch_hit(e,w,g,team,count);
    }
}
