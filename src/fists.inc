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
    float skin[][3]={{.78f,.54f,.37f},{.69f,.55f,.44f},{.57f,.37f,.28f},{.43f,.58f,.32f}};
    const float *c=skin[g->hybrid];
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
            if(g->special==3) cube(fx,.097f,-.167f,.021f,.027f,.11f,.87f,.79f,.57f);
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
        kick_leg_section(g->rope[i],g->rope[i+1],w,w,.19f,.38f,.19f);
        cube(g->rope[i+1][0],g->rope[i+1][1],g->rope[i+1][2],w*1.2f,w*1.2f,w*1.2f,.49f,.62f,.24f);
    }
}
