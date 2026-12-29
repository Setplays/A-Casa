/* Silhuetas em coordenadas locais de 100 x 32. */
static void plate(float x,float y,float w,float h) {
    glBegin(GL_QUADS);
    glVertex2f(x,y); glVertex2f(x+w,y); glVertex2f(x+w,y+h); glVertex2f(x,y+h);
    glEnd();
}
static void silhouette(int gun,float x,float y,float scale,float alpha) {
    glPushMatrix(); glTranslatef(x,y,0); glScalef(scale,scale,1);
    glColor4f(.96f,.93f,.78f,alpha);
    if(gun==WEAPONS) {
        for(int k=0;k<2;k++) {
            float u=28+k*26;
            plate(u+3,3,13,8); plate(u,10,19,10);
            for(int j=0;j<4;j++) plate(u+j*5,20,4,6-(j==3?2:0));
            plate(u+16,12,6,6);
        }
    } else if(gun==PISTOL) {
        plate(29,18,42,8); plate(31,15,31,3); plate(34,24,4,4); plate(65,25,3,2);
        plate(48,10,2,6); plate(39,9,11,2);
        glRotatef(-12,0,0,1); plate(27,8,10,16);
    } else {
        plate(3,10,6,11); plate(8,14,20,6); plate(25,12,25,9);
        plate(47,16,gun==SNIPER?50:45,3);
        plate(32,6,10,2); plate(40,7,2,6);
        glPushMatrix(); glTranslatef(29,14,0); glRotatef(-18,0,0,1); plate(-4,-12,7,13); glPopMatrix();
        if(gun==RIFLE) {
            plate(48,14,27,7); plate(25,23,19,2); plate(26,20,3,4); plate(41,20,3,4);
            plate(74,18,3,7); plate(88,15,8,5); plate(44,6,10,7); plate(46,1,10,5);
        } else if(gun==SNIPER) {
            plate(44,12,21,5); plate(49,5,8,8); plate(92,15,7,5);
            plate(31,21,3,4); plate(49,21,3,4); plate(24,24,37,4);
            plate(22,23,7,6); plate(54,22,9,8); plate(38,27,6,4);
        } else {
            plate(47,11,34,3); plate(52,9,19,7); plate(87,18,3,3);
        }
    }
    glPopMatrix();
}
static int scoped(void) {
    return !watching() && screen==PLAY && locked && keys[RIGHT] && game.weapon==SNIPER && enemies.health>0 &&
           !game.fists && !game.fallen && !game.reloading && !game.frenzy && !infection_warning(&game)
           && !grapple_busy(&enemies) && !game.kick_left && !lan.winner;
}
static void optic(void) {
    float radius=fminf(width,height)*.422f;
    glPushMatrix(); glTranslatef(width*.5f,height*.5f,0);
    glColor4f(.006f,.01f,.009f,.985f);
    glBegin(GL_QUAD_STRIP);
    for(int i=0;i<=144;i++) {
        float a=i*PI/72,x=cosf(a),y=sinf(a);
        glVertex2f(x*radius,y*radius); glVertex2f(x*(width+height),y*(width+height));
    }
    glEnd();
    glColor3f(.015f,.02f,.018f);
    for(int j=0;j<4;j++) {
        plate(3,-.7f,radius-3,1.4f);
        if(j!=1) plate(radius*.56f,-2.5f,radius*.44f,5);
        for(int i=1;i<=6;i++) {
            float h=i%2?3:6;
            plate(radius*i*.08f,-h,1.5f,2*h);
        }
        glRotatef(90,0,0,1);
    }
    glColor3f(1,.18f,.08f); plate(-1.5f,-1.5f,3,3);
    glColor3f(.67f,.79f,.63f); text(-12,-radius-18,"4x");
    glPopMatrix();
}
static void weapon_hud(void) {
    int at=game_slot(&game,game.weapon);
    int next=game.fists && at>=0 && world_weapon_allowed(&world,game.weapon)?at:game_next(&game,&world,game.fists?-1:at);
    float x=width-185;
    for(int row=0;row<2;row++) {
        if(row && next<0) break;
        int slot=row?next:at;
        int gun=row?game.belt[next]-1:game.fists?WEAPONS:game.weapon;
        float y=row?1:37,a=row?.49f:1;
        glColor4f(.97f,.69f,.28f,a); plate(x,y+4,2,26);
        const char *key=gun==WEAPONS?button_name('f'):slot>=0?button_name('1'+slot):"-";
        text(x+9,y+12,key);
        silhouette(gun,x+51,y,1.05f,a);
    }
}
static int picked;
static void move_weapon(int target) {
    if(picked<0 || picked>=WEAPONS || !(game.owned&(1<<picked))) return;
    unsigned command=1+picked*(WEAPONS+1)+target;
    if(!lan.role && !enemies.wave.enabled) game_arrange(&game,&world,command);
    else (lan.role==LAN_GUEST?&lan.outgoing:&local_input)->arrange=command;
}
