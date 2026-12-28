#include "grapple.h"
#include <math.h>
static float clampf(float x,float a,float b) { return fmaxf(a,fminf(x,b)); }
static float smooth(float x) { x=clampf(x,0,1); return x*x*(3-2*x); }
static float lerp_angle(float from,float to,float t) {
    float d=fmodf(to-from+540,360)-180; return from+d*t;
}
int grapple_busy(const Enemies *e) { return e->grab.state!=GRAB_NONE; }
int grapple_animating(const Enemies *e) {
    return e->grab.state!=GRAB_NONE && e->grab.state!=GRAB_DEAD;
}
static int free_path_at(const World *w,float x,float z,float nx,float nz,float radius,float y) {
    float dx=nx-x,dz=nz-z; int n=(int)(hypotf(dx,dz)/.07f)+1;
    for(int i=0;i<=n;i++) if(world_player_blocked(w,x+dx*i/n,y,z+dz*i/n,radius)) return 0;
    return 1;
}
static int free_path(const World *w,float x,float z,float nx,float nz,float radius) {
    return free_path_at(w,x,z,nx,nz,radius,EYE_HEIGHT);
}
static void start_grapple(Grapple *q,const Game *g,float dx,float dz,float distance,float pitch) {
    *q=(Grapple){.state=GRAB_ENTER,.owner=-1,.start_yaw=g->yaw,.start_pitch=g->pitch,
        .target_yaw=atan2f(dz,dx)*180/PI,.target_pitch=pitch,
        .away_x=dx/distance,.away_z=dz/distance};
}

static unsigned holder_mask(const Grapple *grab) {
    if(grab->holders) return grab->holders;
    return grab->owner>=0 && grab->owner<MAX_ZOMBIES?1u<<grab->owner:0;
}

int grapple_count(const Grapple *grab) {
    int count=0;
    for(unsigned bits=holder_mask(grab);bits;bits&=bits-1) count++;
    return count;
}

int grapple_taps_needed(const Grapple *grab) {
    int count=grapple_count(grab);
    return QTE_TAPS+4*(count>1?count-1:0);
}

int grapple_try_start(Enemies *e,const World *w,const Game *g,int index) {
    return grapple_try_zombie(e,w,g,&e->grab,e->health,index);
}

int grapple_try_zombie(Enemies *e,const World *w,const Game *g,Grapple *q,int health,int index) {
    int joining=q->state!=GRAB_NONE;
    if(health<=0 || !g->grounded || index<0 || index>=MAX_ZOMBIES) return 0;
    if(joining) {
        if(q->attacker || q->state==GRAB_DEAD || (q->state!=GRAB_ENTER && q->state!=GRAB_MASH && q->state!=GRAB_PULL) ||
           grapple_count(q)>=GRAB_CAPACITY) return 0;
    } else if(q->cooldown>0) return 0;
    Zombie *z=&e->zombies[index];
    if((z->state!=Z_WALKING&&z->state!=Z_CRAWLING)||z->attack_left>0||z->held) return 0;
    float dx=z->x-g->x,dz=z->z-g->z,dist=hypotf(dx,dz);
    if(dist>(z->kind==SLIME && !joining?6.f:1.15f) || fabsf(g->y-EYE_HEIGHT-z->elevation)>.27f ||
       !free_path_at(w,z->x,z->z,g->x,g->z,.06f,g->y)) return 0;
    /* Nunca inicia uma luta atraves da folha de uma porta ou outro objeto. */
    float o[]={g->x,g->y,g->z};
    float target_y=z->elevation+(z->state==Z_CRAWLING?.55f:1.65f);
    float d[]={dx,target_y-g->y,dz},len=sqrtf(dx*dx+d[1]*d[1]+dz*dz);
    if(len>.001f) { for(int i=0;i<3;i++) d[i]/=len;
        if(world_ray(w,o,d,len+.01f)<len-.12f) return 0;
    }
    if(dist<.8f) {
        /* Se o jogador entrou no collider do inimigo, separa-os sem atravessar paredes. */
        float a=g->yaw*PI/180;
        if(dist<.01f) { dx=cosf(a); dz=sinf(a); dist=1; }
        float nx=g->x+dx/dist*.95f,nz=g->z+dz/dist*.95f;
        if(!free_path_at(w,z->x,z->z,nx,nz,.30f,g->y)) return 0;
        z->x=nx; z->z=nz; dx=nx-g->x; dz=nz-g->z; dist=hypotf(dx,dz);
    }
    if(z->state==Z_CRAWLING) z->crippled=1;
    if(!joining) {
        start_grapple(q,g,dx,dz,dist,z->crippled||z->state==Z_CRAWLING?-8:3);
        q->owner=index;
    }
    q->holders=holder_mask(q)|(1u<<index);
    if(joining) z->grab_pose=.22f;
    z->yaw=atan2f(-dx,-dz)*180/PI; z->dir_x=z->dir_z=0;
    z->held=z->kind==SLIME && !joining?2:1;
    z->severed=z->rescue_hits=0;
    if(z->held==2) {
        q->state=GRAB_PULL;
        z->tether_x=g->x; z->tether_y=g->y-.45f; z->tether_z=g->z;
    }
    return 1;
}
int grapple_try_player(Enemies *e,const World *w,const Game *victim,Game *attacker,int slot) {
    if(e->health<=0 || grapple_busy(e) || e->grab.cooldown>0 || victim->frenzy ||
       !victim->grounded || !attacker->grounded || !attacker->frenzy ||
       fabsf(victim->y-attacker->y)>.55f) return 0;
    float dx=attacker->x-victim->x,dz=attacker->z-victim->z;
    float dist=hypotf(dx,dz);
    if(dist>1.15f || !free_path(w,victim->x,victim->z,attacker->x,attacker->z,.06f)) return 0;
    if(dist<.83f) {
        if(dist<.01f) {
            float angle=victim->yaw*PI/180;
            dx=cosf(angle); dz=sinf(angle); dist=1;
        }
        float x=victim->x+dx/dist*.88f, z=victim->z+dz/dist*.88f;
        if(!free_path(w,attacker->x,attacker->z,x,z,PLAYER_RADIUS)) return 0;
        attacker->x=x; attacker->z=z;
    }
    start_grapple(&e->grab,victim,dx,dz,dist,3);
    e->grab.attacker=slot+1;
    attacker->yaw=atan2f(-dz,-dx)*180/PI;
    return 1;
}

void grapple_cancel_player(Grapple *grab) {
    *grab=(Grapple){.owner=-1,.cooldown=4};
}

void grapple_update_player(Enemies *e,const World *w,Game *victim,Game *attacker,float dt) {
    Grapple *q=&e->grab;
    if(!q->attacker) return;
    if(!attacker || !attacker->frenzy || e->health<=0) {
        grapple_cancel_player(q);
        return;
    }
    q->age+=dt;
    switch(q->state) {
    case GRAB_ENTER: {
        float t=smooth(q->age/GRAB_ENTER_SECONDS);
        victim->yaw=lerp_angle(q->start_yaw,q->target_yaw,t);
        victim->pitch=q->start_pitch+(q->target_pitch-q->start_pitch)*t;
        if(q->age>=GRAB_ENTER_SECONDS) { q->state=GRAB_MASH; q->age=0; }
        break;
    }
    case GRAB_MASH:
        if(q->age>=QTE_SECONDS) { q->state=GRAB_BITE; q->age=0; }
        break;
    case GRAB_PUNCH:
        if(q->age>=GRAB_PUNCH_SECONDS) { q->state=GRAB_PUSH; q->age=0; }
        break;
    case GRAB_PUSH: {
        float x=attacker->x+q->away_x*3.2f*dt, z=attacker->z+q->away_z*3.2f*dt;
        if(free_path(w,attacker->x,attacker->z,x,z,PLAYER_RADIUS)) {
            attacker->x=x; attacker->z=z;
        }
        if(q->age>=GRAB_PUSH_SECONDS) grapple_cancel_player(q);
        break;
    }
    case GRAB_BITE:
        if(q->age>=GRAB_BITE_SECONDS) {
            if(!victim->hybrid && !victim->infected) { victim->infected=1; victim->infection_clock=22; }
            e->hurt=.35f;
            grapple_cancel_player(q);
        }
        break;
    default:
        grapple_cancel_player(q);
        break;
    }
}
void grapple_input(Enemies *e,int down) {
    Grapple *q=&e->grab;
    if(down && !q->key_held && q->state==GRAB_MASH &&
       (q->owner<0 || grapple_count(q)>1 || (e->zombies[q->owner].kind!=MUSCLE && e->zombies[q->owner].kind!=SLIME))) {
        int needed=grapple_taps_needed(q);
        if(q->taps<needed) q->taps++;
        q->pulse=.15f;
        if(q->taps>=needed) { q->state=GRAB_PUNCH; q->age=0; }
    }
    q->key_held=down!=0;
}
static void push_zombie(Enemies *e,const World *w,Zombie *z,float dx,float dz) {
    float nx=z->x+dx,nz=z->z+dz;
    if(!free_path_at(w,z->x,z->z,nx,nz,.34f,EYE_HEIGHT+z->elevation)) return;
    for(int i=0;i<MAX_ZOMBIES;i++) {
        const Zombie *a=&e->zombies[i];
        if(a==z||a->state==Z_UNUSED||a->state==Z_DEAD || fabsf(a->elevation-z->elevation)>.65f) continue;
        if(hypotf(a->x-nx,a->z-nz)<.65f) return;
    }
    z->x=nx; z->z=nz;
}
static void release_zombie(Zombie *z,int stun) {
    z->held=z->severed=0;
    z->grab_pose=z->bite_pose=z->knock_pose=0; z->mounted=0;
    z->attack_left=4;
    if(stun && (z->state==Z_WALKING || z->state==Z_CRAWLING || z->state==Z_STUNNED)) {
        z->state=Z_STUNNED;
        z->age=0;
    }
}

void grapple_release(Enemies *e,Grapple *q) {
    if(!q->attacker && q->state!=GRAB_NONE && q->state!=GRAB_DEAD) {
        unsigned mask=holder_mask(q);
        for(int i=0;i<MAX_ZOMBIES;i++) if(mask&(1u<<i))
            release_zombie(&e->zombies[i],0);
    }
    grapple_cancel_player(q);
}

static void prune_secondary(Enemies *e,const World *w,const Game *g,Grapple *q,float dt) {
    for(int i=0;i<MAX_ZOMBIES;i++) if(i!=q->owner && (q->holders&(1u<<i))) {
        Zombie *z=&e->zombies[i];
        if(z->state==Z_DEAD || z->state==Z_UNUSED || z->severed) {
            release_zombie(z,0);
            q->holders&=~(1u<<i);
            continue;
        }
        if(q->state==GRAB_PUSH) {
            float dx=z->x-g->x,dz=z->z-g->z,distance=fmaxf(.1f,hypotf(dx,dz));
            z->grab_pose=fmaxf(0,z->grab_pose-2*dt);
            z->knock_pose=sinf(clampf(q->age/GRAB_PUSH_SECONDS,0,1)*PI);
            push_zombie(e,w,z,dx/distance*2.2f*dt,dz/distance*2.2f*dt);
        } else if(q->state!=GRAB_FALL) {
            z->grab_pose=fminf(1,z->grab_pose+3*dt);
        } else z->grab_pose=fmaxf(0,z->grab_pose-3*dt);
    }
}

void grapple_update(Enemies *e,const World *w,Game *g,float dt) {
    dt=clampf(dt,0,.02f); Grapple *q=&e->grab;
    q->cooldown=fmaxf(0,q->cooldown-dt); q->pulse=fmaxf(0,q->pulse-dt);
    if(!grapple_animating(e)||q->attacker) return;
    if(q->owner<0||q->owner>=MAX_ZOMBIES) { q->state=GRAB_NONE; return; }
    prune_secondary(e,w,g,q,dt);
    Zombie *z=&e->zombies[q->owner];
    if((q->state!=GRAB_FALL && e->health>0 && z->severed) ||
       ((q->state<=GRAB_BITE || q->state==GRAB_PULL) && e->health>0 && (z->state==Z_UNUSED||z->state==Z_DEAD))) {
        if(z->kind==MUSCLE && z->severed && z->state!=Z_DEAD) {
            push_zombie(e,w,z,q->away_x*.65f,q->away_z*.65f);
            z->stun=3; z->knock_pose=1;
        }
        release_zombie(z,0);
        q->holders&=~(1u<<q->owner);
        for(int i=0;i<MAX_ZOMBIES;i++) if(q->holders&(1u<<i)) {
            q->owner=i;
            q->state=GRAB_MASH;
            q->age=fminf(q->age,QTE_SECONDS-1);
            return;
        }
        grapple_cancel_player(q); q->cooldown=1;
        return;
    }
    z->flash=fmaxf(0,z->flash-dt);
    q->age+=dt;
    if(q->state==GRAB_PULL) {
        float dx=z->x-g->x,dz=z->z-g->z,dist=hypotf(dx,dz);
        if(dist<1.0f) { q->state=GRAB_BITE; q->age=0; }
        else {
            float nx=g->x+dx/dist*3.6f*dt,nz=g->z+dz/dist*3.6f*dt;
            if(!world_player_blocked(w,nx,g->y,nz,PLAYER_RADIUS) && q->age<3.0f) {
                g->x=nx; g->z=nz;
                g->yaw=atan2f(dz,dx)*180/PI; g->pitch=-7;
            } else z->severed=1;
        }
        z->tether_x=g->x; z->tether_y=g->y-.45f; z->tether_z=g->z;
    } else if(q->state==GRAB_ENTER) {
        float t=smooth(q->age/GRAB_ENTER_SECONDS);
        z->grab_pose=t;
        g->yaw=lerp_angle(q->start_yaw,q->target_yaw,t);
        g->pitch=q->start_pitch+(q->target_pitch-q->start_pitch)*t;
        if(q->age>=GRAB_ENTER_SECONDS) { q->state=GRAB_MASH; q->age=0; }
    } else if(q->state==GRAB_MASH) {
        z->grab_pose=1;
        if(z->mounted) z->bite_pose=.17f+.17f*(.5f+.5f*sinf(q->age*13));
        if(q->age>=QTE_SECONDS) { q->state=GRAB_BITE; q->age=0; }
    } else if(q->state==GRAB_PUNCH) {
        z->grab_pose=1;
        z->bite_pose=fmaxf(0,z->bite_pose-3*dt);
        if(q->age>=GRAB_PUNCH_SECONDS*.5f) z->flash=.12f;
        if(q->age>=GRAB_PUNCH_SECONDS) {
            q->state=GRAB_PUSH; q->age=0; z->state=Z_STUNNED; z->age=0;
        }
    } else if(q->state==GRAB_PUSH) {
        float t=clampf(q->age/GRAB_PUSH_SECONDS,0,1);
        z->grab_pose=1-smooth(t); z->knock_pose=sinf(t*PI);
        push_zombie(e,w,z,q->away_x*3.2f*dt,q->away_z*3.2f*dt);
        if(q->age>=GRAB_PUSH_SECONDS) {
            unsigned mask=holder_mask(q);
            for(int i=0;i<MAX_ZOMBIES;i++) if(mask&(1u<<i)) release_zombie(&e->zombies[i],1);
            g->yaw=q->target_yaw; g->pitch=q->target_pitch;
            grapple_cancel_player(q);
        }
    } else if(q->state==GRAB_BITE) {
        z->grab_pose=1; z->bite_pose=smooth(q->age/(GRAB_BITE_SECONDS*.6f));
        q->blood=clampf((q->age-.28f)*1.7f,0,.7f);
        if(q->age>.35f) { e->health=0; e->hurt=.25f; g->torn=z->kind==MUSCLE; }
        if(z->kind==MUSCLE) z->knock_pose=sinf(q->age*12)*.4f;
        if(q->age>=GRAB_BITE_SECONDS) { q->state=GRAB_FALL; q->age=0; }
    } else if(q->state==GRAB_FALL) {
        z->grab_pose=1-smooth(q->age/.6f); z->bite_pose=z->grab_pose;
        q->blood=fminf(1,.7f+q->age*.3f);
        if(q->age>=GRAB_FALL_SECONDS) {
            q->state=GRAB_DEAD; q->age=0; e->health=0; z->grab_pose=z->bite_pose=0;
            unsigned mask=holder_mask(q);
            for(int i=0;i<MAX_ZOMBIES;i++) if(mask&(1u<<i)) release_zombie(&e->zombies[i],0);
            q->holders=0; q->owner=-1;
        }
    }
}
PlayerView grapple_view(const Enemies *e,const Game *g) {
    const Grapple *q=&e->grab;
    PlayerView v={g->x,game_eye(g),g->z,g->yaw,g->pitch,0};
    if(q->state==GRAB_NONE && infection_warning(g)) {
        float pose=infection_warning_pose(g);
        v.pitch=g->pitch+(-55-g->pitch)*pose;
        v.roll=sinf(g->infection_clock*15)*1.8f*pose;
    } else if(q->state==GRAB_NONE && g->frenzy) {
        v.pitch=-55*(1-smooth(g->frenzy_age/.25f));
        v.roll=sinf(g->bob)*1.4f;
    } else if(q->state==GRAB_MASH||q->state==GRAB_ENTER) {
        float strength=q->state==GRAB_MASH?1:clampf(q->age/GRAB_ENTER_SECONDS,0,1);
        v.yaw+=sinf(q->age*23)*.65f*strength;
        v.pitch+=sinf(q->age*31)*.6f*strength; v.roll=sinf(q->age*19)*1.2f*strength;
    } else if(q->state==GRAB_PUNCH) {
        float t=q->age/GRAB_PUNCH_SECONDS; v.pitch-=sinf(t*PI)*3; v.roll=-sinf(t*PI)*4;
    } else if(q->state==GRAB_BITE || q->state==GRAB_PULL) {
        v.pitch-=sinf(q->age*12)*3; v.roll=sinf(q->age*15)*5;
    } else if(q->state==GRAB_FALL||q->state==GRAB_DEAD) {
        float t=q->state==GRAB_DEAD?1:smooth(q->age/GRAB_FALL_SECONDS);
        v.y=g->y-(EYE_HEIGHT-.24f)*t; v.roll=t*68;
        v.pitch=g->pitch+(-24-g->pitch)*t;
    }
    if(q->prone) {
        float floor=g->y-EYE_HEIGHT;
        float pose=q->state==GRAB_ENTER?smooth(q->age/GRAB_ENTER_SECONDS):1;
        if(q->state==GRAB_PUSH) pose=1-smooth(q->age/GRAB_PUSH_SECONDS);
        v.y=g->y-(EYE_HEIGHT-.29f)*pose;
        v.pitch+=(61-v.pitch)*pose;
        v.roll+=14*pose;
        if(q->state==GRAB_DEAD || q->state==GRAB_FALL) {
            v.y=floor+.25f; v.pitch=26; v.roll=48;
        }
    }
    return v;
}
