static const float mutation[][3]={{.78f,.54f,.37f},{.49f,.51f,.29f},{.61f,.28f,.20f},{.034f,.043f,.059f}};
static void slime(float x,float y,float z,float s,float phase) {
    black_slime(x,y,z,s,world.clock+phase,option[DETAILS] && !casting,option[PARTICLES]);
}
static void hybrid_chest(int kind) {
    if(kind==H_SLIME) {
        slime(-.25f,.12f,.10f,1.21f,0);
        slime(-.13f,-.04f,.19f,.88f,.42f);
        slime(-.22f,.07f,-.23f,1.21f,.78f);
    } else if(kind==H_MUSCLE) {
        for(int side=-1;side<=1;side+=2) {
            cube(side*.366f,.145f,0,.30f,.34f,.43f,.55f,.21f,.15f);
            cube(side*.36f,.194f,.20f,.25f,.05f,.055f,.82f,.46f,.25f);
            cube(side*.164f,.128f,.18f,.30f,.225f,.135f,.62f,.28f,.18f);
            cube(side*.15f,.145f,-.232f,.28f,.26f,.21f,.52f,.22f,.14f);
        }
    } else if(kind==H_VIRAL) {
        for(int j=0;j<5;j++) {
            cube(.19f-j*.068f,.20f-j*.068f,.214f,.091f,.086f,.066f,.58f,.105f,.06f);
            cube(0,.268f-j*.102f,-.339f,.082f,.083f,.135f,.68f,.28f,.16f);
        }
    }
}
static void hybrid_face(int kind) {
    if(kind==H_SLIME) {
        slime(-.126f,-.006f,.137f,.674f,.63f);
        cube(-.107f,.029f,.247f,.078f,.032f,.024f,.99f,.75f,.17f);
    } else if(kind==H_VIRAL) {
        cube(.078f,-.044f,.187f,.205f,.24f,.04f,.43f,.49f,.22f);
        cube(.098f,.038f,.216f,.082f,.037f,.027f,1,.69f,.08f);
        for(int j=0;j<3;j++) cube(.068f+j*.044f,-.07f,.215f,.02f,.106f,.025f,.58f,.08f,.035f);
    } else if(kind==H_MUSCLE) {
        cube(0,-.126f,.12f,.40f,.144f,.184f,.53f,.235f,.145f);
        cube(0,-.092f,.222f,.215f,.038f,.023f,.87f,.71f,.51f);
    }
}
static void hybrid_hand(int kind,int side,float x,float y,float z,float s) {
    const float *c=mutation[kind];
    if(kind==H_MUSCLE) s*=1.32f;
    cube(x,y,z,s,s,s,c[0],c[1],c[2]);
    if(kind==H_SLIME) slime(x,y,z+s*.23f,s*3.5f,side+1);
    if(kind==H_VIRAL) for(int i=-1;i<=1;i++)
        cube(x+i*s*.29f,y,z+s*.62f,.024f,.03f,.106f,.88f,.78f,.55f);
}
static float punch_pose(const Game *g,int side) {
    if(g->special==3) return fmaxf(0,side*sinf(17*g->ability));
    if(!g->punch || side!=(g->combo==2?1:-1)) return 0;
    float t=.36f-g->punch;
    return smooth_step(t/.14f)*(1-smooth_step((t-.16f)/.2f));
}
static void draw_fists(const Game *g) {
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity();
    gluPerspective(65,(float)width/height,.035,6);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST); glDisable(GL_FOG);
    float kick=kick_extension(g);
    draw_first_person_kick(g,kick);
    const float *c=mutation[g->hybrid];
    for(int side=-1;side<=1;side+=2) {
        float reach=punch_pose(g,side),sweep=sinf(reach*PI);
        int up=g->combo==3 && !g->special;
        if(g->special==1 && side==1) reach=.34f;
        float bob=.022f*sinf(g->bob+side)*g->motion;
        float wrist[]={side*(.32f-.30f*reach+.08f*sweep),
            -.23f+bob+.16f*reach+(up?.16f*reach-.16f*sweep:.04f*sweep)-kick*.39f,
            -.64f-reach*(up?.38f:.75f)};
        float elbow[]={side*(.46f+.12f*sweep),-.57f+.22f*reach,-.22f};
        float run=g->run_pose*(1-kick)*(1-smooth_step(g->punch/.06f))*(g->special==0);
        float cycle=g->bob+(side<0?PI:0),drive=sinf(cycle),lift=cosf(cycle);
        float skid=g->slide>0?sinf(PI*g->slide/SLIDE_TIME):0;
        wrist[0]+=side*(run*(.065f-.17f*drive)+skid*.21f);
        wrist[1]+=run*(-.12f+.22f*drive+.07f*lift)-.09f*skid;
        wrist[2]+=run*(-.075f-.23f*drive+.07f*lift)-.15f*skid;
        elbow[0]+=side*run*(.11f-.08f*drive);
        elbow[1]+=run*(.13f*drive+.07f*lift);
        elbow[2]-=run*(.13f+.19f*drive);
        kick_leg_section(elbow,wrist,.138f,.145f,.16f,.25f,.29f);
        glPushMatrix(); glTranslatef(wrist[0],wrist[1],wrist[2]);
        glRotatef(side*(15-55*reach),0,1,0); glRotatef(side*(12+reach*42),0,0,1);
        glRotatef(side*(run*(34+22*drive)+skid*58),0,0,1);
        glRotatef(run*(18*lift-22),1,0,0);
        glRotatef(up?reach*58:reach*12,1,0,0);
        if(g->hybrid==H_MUSCLE) glScalef(1.32f,1.32f,1.32f);
        cube(0,-.035f,.05f,.152f,.14f,.065f,.24f,.35f,.38f);
        cube(0,.023f,-.035f,.164f,.151f,.16f,c[0],c[1],c[2]);
        for(int j=0;j<4;j++) {
            float fx=side*(j-1.5f)*.041f;
            cube(fx,.086f-j*.005f,-.082f,.039f,.072f,.096f,c[0]*1.1f,c[1]*1.1f,c[2]*1.1f);
            if(g->hybrid==H_VIRAL) cube(fx,.097f,-.167f,.021f,.027f,.11f,.87f,.79f,.57f);
        }
        if(g->hybrid==H_SLIME) {
            slime(.025f*side,.03f,.017f,.55f,1+side*.42f);
            slime(-.046f*side,.072f,-.048f,.34f,1-side*.34f);
        } else if(g->hybrid==H_MUSCLE) {
            for(int i=-1;i<=1;i++) cube(i*.047f,.084f,.04f,.028f,.036f,.05f,.85f,.49f,.25f);
        }
        cube(-side*.077f,.008f,-.07f,.062f,.078f,.112f,c[0]*.9f,c[1]*.9f,c[2]*.9f);
        glPopMatrix();
    }
    glEnable(GL_FOG); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
}
static void draw_rope(const Game *g) {
    if(g->special!=1 || g->fallen) return;
    for(int i=0;i<9;i++) {
        float w=.145f-.006f*i;
        kick_leg_section(g->rope[i],g->rope[i+1],w,w,.026f,.034f,.054f);
        cube(g->rope[i+1][0],g->rope[i+1][1],g->rope[i+1][2],w*1.2f,w*1.2f,w*1.2f,.067f,.083f,.107f);
    }
}
