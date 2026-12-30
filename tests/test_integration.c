/* Exercita os callbacks reais com um contexto grafico.
   Precisa de display/GLX; nao faz parte dos testes sem janela. */
#define main casa_application_main
#include "../src/main.c"
#undef main
#include <assert.h>
int main(int argc,char **argv) {
    glutInit(&argc,argv); glutInitDisplayMode(GLUT_DOUBLE|GLUT_RGBA|GLUT_DEPTH);
    glutInitWindowSize(width,height); int window=glutCreateWindow("A Casa");
    world_init(&world); game_init(&game); enemies_init(&enemies,7);
    reshape(width,height); glEnable(GL_DEPTH_TEST);
    screen=PLAY; capture(1);
    game.z=16;
    key_down('c',0,0);
    for(int i=0;i<25;i++) simulation_step(LAN_TICK);
    assert(game.crouch==1 && game_eye(&game)<1.1f && !game.slide);
    key_up('c',0,0); key_down('w',0,0); special_down(GLUT_KEY_SHIFT_L,0,0);
    for(int i=0;i<48;i++) simulation_step(LAN_TICK);
    assert(game.run_pose>.5f);
    special_down(GLUT_KEY_CTRL_R,0,0); simulation_step(LAN_TICK);
    assert(game.slide>0);
    float start=game.z;
    special_up(GLUT_KEY_CTRL_R,0,0); special_up(GLUT_KEY_SHIFT_L,0,0); key_up('w',0,0);
    for(int i=0;i<120;i++) simulation_step(LAN_TICK);
    assert(game.z<start-4 && !game.slide && !game.crouch);
    world.clock=80; display();
    if(!getenv("A_CASA_CLASSICO")) assert(scene_program && sky_program);
    assert(rainfall==1 && day_factor==1 && shelter[cell(0)][cell(0)]>3);
    world_hit(&world,0,4,0,0,-1,0,.04f,10); update_cover();
    assert(world.roofs==1 && shelter[cell(0)][cell(0)]>3);
    world_hit(&world,0,3,0,0,-1,0,.04f,10); update_cover(); assert(shelter[cell(0)][cell(0)]<3);
    world.clock=260; display();
    assert(!rainfall && !day_factor && glGetError()==GL_NO_ERROR);
    game_init(&game); enemies_init(&enemies,7); world_init(&world);
    capture(0);
    mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,width-100,25);
    assert(enemies.spawning && !locked); /* botao clicavel sem retomar partida */
    mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,width-100,25);
    assert(!enemies.spawning && !locked);
    key_down('z',0,0); assert(enemies.spawning);
    capture(1); game.z=18; game.y=1.78f;
    enemies.zombies[0]=(Zombie){0}; enemies.zombies[0].state=Z_WALKING;
    enemies.zombies[0].z=12;
    mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,width/2,height/2);
    assert(enemies.kills==1 && enemies.zombies[0].state==Z_DEAD && game.magazine==11);
    key_down('t',0,0);
    assert(enemies.health==100 && !enemies.spawning && enemies_alive(&enemies)==0 && game.magazine==12);
    /* Verifica renderizacao de todas as posturas, inclusive corpo enterrado. */
    game.z=18;
    for(int i=0;i<5;i++) {
        Zombie *z=&enemies.zombies[i]; z->x=-4+i*2.0f; z->z=12;
        z->state=i==0?Z_RISING:i==1?Z_WALKING:i==2?Z_FALLING:i==3?Z_CRAWLING:Z_DEAD;
        z->age=i==0?1.5f:.35f; z->death_y=1; z->yaw=0;
    }
    display(); assert(glGetError()==GL_NO_ERROR);
    enemies.health=0; capture(0); int ammo=game.magazine;
    mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,width/2,height/2); assert(!locked && game.magazine==ammo);
    key_down('t',0,0); assert(locked && enemies.health==100);
    /* Agarramento real: bloqueia movimento, tiro, recarga e a acao da porta. */
    game.z=4.55f; enemies.zombies[0]=(Zombie){0};
    enemies.zombies[0].state=Z_WALKING; enemies.zombies[0].z=3.6f;
    simulation_step(1.0f/120); assert(enemies.grab.state==GRAB_ENTER);
    float anchor_x=game.x,anchor_z=game.z;
    keys['w']=1;
    for(int i=0;i<65;i++) simulation_step(1.0f/120);
    assert(enemies.grab.state==GRAB_MASH && game.x==anchor_x && game.z==anchor_z);
    int door=world.houses[0].open;
    key_down('e',0,0);
    for(int i=0;i<30;i++) key_down('e',0,0);
    assert(enemies.grab.taps==1 && world.houses[0].open==door);
    key_up('e',0,0);
    int bullets=game.magazine;
    mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,width/2,height/2);
    key_down('r',0,0); assert(game.magazine==bullets && !game.reloading);
    float yaw=game.yaw; mouse_move(width/2+20,height/2+10); assert(game.yaw==yaw);
    capture(0); float age=enemies.grab.age; timer(0);
    assert(enemies.grab.age==age); key_down('e',0,0); assert(enemies.grab.taps==1);
    capture(1);
    for(int i=1;i<QTE_TAPS;i++) { key_down('e',0,0); key_up('e',0,0); }
    assert(enemies.grab.state==GRAB_PUNCH);
    for(int i=0;i<135;i++) simulation_step(1.0f/120);
    assert(!grapple_busy(&enemies) && enemies.health==100);
    /* Renderiza cada fase de forma reproduzivel, incluindo a camera no chao. */
    const char *phases[]={"grab","punch","push","bite","fall","dead"};
    const GrabState states[]={GRAB_MASH,GRAB_PUNCH,GRAB_PUSH,GRAB_BITE,GRAB_FALL,GRAB_DEAD};
    for(int i=0;i<6;i++) {
        game_init(&game); enemies_init(&enemies,7); setup_qte_preview(phases[i]);
        assert(enemies.grab.state==states[i]);
        display(); assert(glGetError()==GL_NO_ERROR);
    }
    key_down('t',0,0);
    assert(enemies.grab.state==GRAB_NONE && enemies.grab.blood==0 && enemies.health==100);
    /* Menus usam as mesmas coordenadas normalizadas em qualquer janela. */
    go_home();
    assert(screen==HOME && !locked);
    menu_click(width/2,height*365/600);
    assert(screen==SETTINGS);
    menu_click(width/2,height*190/600); assert(screen==OPTIONS);
    menu_click(width*310/960,height*455/600);
    for(int i=0;i<RUN_TOGGLE;i++) assert(!option[i]);
    display(); assert(!glGetError());
    for(int i=0;i<OPTION_COUNT;i++)
        menu_click(width*(305+256*(i%2))/960,height*(195+58*(i/2))/600);
    memset(option,0,sizeof option); load_sensitivity();
    for(int i=0;i<OPTION_COUNT;i++) assert(option[i]);
    display(); assert(!glGetError());
    key_down(27,0,0); assert(screen==SETTINGS);
    menu_click(width/2,height*410/600); assert(screen==CONTROLS);
    display();
    menu_click(width*300/960,height*310/600);
    assert(listening==6);
    mouse_click(GLUT_RIGHT_BUTTON,GLUT_DOWN,0,0);
    assert(action_for(RIGHT)=='e');
    bindings[6].button='e'; load_sensitivity(); assert(action_for(RIGHT)=='e');
    listening=6; key_down('w',0,0);
    assert(action_for('w')=='e' && action_for(RIGHT)=='w');
    menu_click(width*300/960,height*490/600); assert(action_for('w')=='w');
    key_down(27,0,0); assert(screen==SETTINGS);
    menu_click(width*530/960,height/2);
    assert(sensitivity>200);
    menu_click(width/2,height*350/600);
    assert(sensitivity==100);
    load_sensitivity(); assert(sensitivity==100);
    menu_click(width/2,height*465/600);
    menu_click(width/2,height*310/600);
    assert(screen==MULTIPLAYER);
    start_lan(LAN_GUEST);
    assert(!lan.role && strstr(menu_status,"IPv4"));
    for(const char *ip="127.0.0.1";*ip;ip++) menu_key((unsigned char)*ip);
    assert(strcmp(address,"127.0.0.1")==0);
    snprintf(port_text,sizeof port_text,"%d",LAN_PORT+2);
    start_lan(LAN_HOST);
    assert(lan.role==LAN_HOST && screen==PLAY && locked && session_port==LAN_PORT+2);
    key_down('\t',0,0); assert(roster); display(); key_up('\t',0,0); assert(!roster);
    key_down('w',0,0); special_down(GLUT_KEY_SHIFT_L,0,0); special_up(GLUT_KEY_SHIFT_L,0,0);
    assert(sprinting()); key_down('a',0,0); key_up('w',0,0); assert(sprinting());
    key_up('a',0,0); key_down('w',0,0); assert(!sprinting()); key_up('w',0,0);
    key_down('c',0,0); key_up('c',0,0); assert(ducking());
    special_down(GLUT_KEY_CTRL_L,0,0); special_up(GLUT_KEY_CTRL_L,0,0); assert(!ducking());
    option[RUN_TOGGLE]=option[DUCK_TOGGLE]=0; save_sensitivity();
    for(int j=H_VIRAL;j<=H_SLIME;j++) {
        game.hybrid=j; game.fists=1; display(); game.fists=0; display();
        assert(!glGetError());
    }
    game.hybrid=HUMAN;
    lan.role=LAN_GUEST; lan.ready=1;
    int rounds=game.magazine;
    predict_shot(); assert(local_flash>0 && game.magazine==rounds);
    lan.role=LAN_HOST; lan.ready=0;
    /* As teclas e o HUD usam o mesmo estado de resgate da partida LAN. */
    lan.ready=1;
    game.x=6; game.z=8;
    lan.members[1].active=1;
    game_init(&lan.members[1].game); lan.members[1].game.x=6; lan.members[1].game.z=9.3f;
    lan.members[2].active=lan.members[3].active=1;
    for(int i=2;i<LAN_PLAYERS;i++) {
        game_init(&lan.members[i].game);
        lan.members[i].game.x=-4.f*i;
        lan.members[i].player.health=100;
    }
    lan.members[1].player.health=0; lan.members[1].player.grab.state=GRAB_DEAD;
    key_down('g',0,0); simulation_step(1.0f/120);
    assert(lan.members[1].drag_owner==1);
    display(); assert(glGetError()==GL_NO_ERROR);
    key_up('g',0,0); key_down('g',0,0); key_up('g',0,0);
    simulation_step(1.0f/120);
    assert(!lan.members[1].drag_owner);
    key_down('e',0,0); simulation_step(1.0f/120);
    assert(lan.members[1].revive_progress>0);
    display(); assert(glGetError()==GL_NO_ERROR);
    for(int i=0;i<360;i++) simulation_step(1.0f/120);
    key_up('e',0,0);
    assert(lan.members[1].player.health==50 && !lan.members[1].revive_progress);
    key_down(27,0,0);
    assert(screen==PAUSE && !locked);
    menu_click(width/2,height*310/600);
    assert(screen==SESSION && !locked);
    display(); assert(glGetError()==GL_NO_ERROR);
    menu_key(27); assert(screen==PAUSE);
    menu_click(width/2,height*365/600);
    assert(screen==HOME && !lan.role);
    menu_click(width/2,height*250/600);
    assert(screen==PLAY && !lan.role && locked);
    enemies.wave.rest=60; game.wallet=1200;
    key_down('b',0,0);
    assert(screen==SHOP && !locked);
    display(); assert(glGetError()==GL_NO_ERROR);
    menu_click(width*350/960,height*317/600);
    simulation_step(1.0f/120);
    assert(game.weapon==RIFLE && game.wallet==850);
    menu_key('v');
    simulation_step(1.0f/120);
    assert(screen==PLAY && enemies.wave.number==2);
    for(int i=0;i<5;i++) {
        enemies.zombies[i]=(Zombie){.kind=i,.state=Z_WALKING,.x=-2+i,.z=5.5f};
    }
    game.infected=1; game.infection_clock=1;
    assert(grapple_view(&enemies,&game).pitch<-45);
    display(); assert(glGetError()==GL_NO_ERROR);
    game.frenzy=1; game.frenzy_age=.5f; game.episodes=1;
    display(); assert(glGetError()==GL_NO_ERROR);
    enemies.campaign=(Campaign){.phase=ROUTE_VOTE,.clock=30}; enemies.wave.number=5;
    screen=ROUTE; menu_key('2');
    assert(local_input.actions&LAN_ROUTE_B);
    display(); assert(glGetError()==GL_NO_ERROR);
    enemies.campaign=(Campaign){.deer_alive=1,.deer_x=1,.deer_z=4};
    screen=PLAY;
    for(int map=MAP_CITY;map<MAP_COUNT;map++) {
        world_load(&world,(MapId)map);
        display(); assert(glGetError()==GL_NO_ERROR);
    }
    world_load(&world,MAP_MANSION); enemies.wave.number=11; enemies.wave.rest=30;
    game.wallet=200; game.infected=game.frenzy=0;
    screen=SHOP; menu_click(width*277/960,height*421/600);
    assert(local_input.buy==2*WEAPONS+1);
    simulation_step(1.0f/120);
    assert(enemies.campaign.traps[0]>0 && game.wallet==100);
    display(); assert(glGetError()==GL_NO_ERROR);
    screen=PLAY; game_init(&game);
    lan.ready=1; lan.slot=0;
    lan.members[1]=(LanMember){.active=1,.game=game,.player={.health=100}};
    lan.members[1].game.x=1.4f; lan.members[1].game.z=5;
    lan.members[1].game.motion=.9f; lan.members[1].game.bob=1;
    for(int weapon=PISTOL;weapon<WEAPONS;weapon++) {
        game.weapon=lan.members[1].game.weapon=weapon;
        game.flash_left=lan.members[1].game.flash_left=.06f;
        game.reloading=1; game.reload_left=weapons[weapon].reload*.6f;
        display(); assert(glGetError()==GL_NO_ERROR);
    }
    lan.members[1].game.frenzy=1;
    display(); assert(glGetError()==GL_NO_ERROR);
    screen=PLAY; key_down('q',0,0); assert(screen==PLAY);
    key_down(27,0,0); assert(screen==PAUSE);
    menu_click(width/2,height*423/600); assert(screen==SETTINGS && settings_back==PAUSE);
    menu_click(width*520/960,height*300/600); assert(sensitivity>100);
    menu_key(27); assert(screen==PAUSE); menu_key(27); assert(screen==PLAY);
    world_init(&world); game_init(&game); enemies_init(&enemies,7);
    game.x=7;
    enemies.zombies[0]=(Zombie){.state=Z_WALKING,.x=7,.z=6.45f,
                                .wound_count=2,.wounds={2048+2+5*4+3*32+4*256,2048+1+5*4+5*32+2*256}};
    key_down('e',0,0); key_up('e',0,0);
    for(int i=0;i<23;i++) simulation_step(1.0f/120);
    assert(game.kick_left>0 && enemies.zombies[0].state==Z_RAGDOLL);
    enemies.impacts[0]=(BloodImpact){.x=7,.y=1.4f,.z=6,.age=.18f,.strength=3,.id=1};
    enemies.impact_cursor=1;
    display(); assert(glGetError()==GL_NO_ERROR);
    world_load(&world,MAP_CITY);
    display(); assert(glGetError()==GL_NO_ERROR);
    world_init(&world); game_init(&game); enemies_init(&enemies,1); wave_start(&enemies);
    enemies.wave.pending=4; assert(!wave_highlight(&enemies));
    enemies.wave.pending=3; assert(wave_highlight(&enemies));
    enemies.wave.pending=6; enemies.wave.elapsed=59.999f;
    wave_tick(&enemies,&world,(Game *[]){&game},1,0,LAN_TICK); assert(wave_highlight(&enemies));
    enemies.wave.rest=1; assert(!wave_highlight(&enemies));
    enemies.wave.rest=0; enemies.spawning=0;
    enemies.zombies[0]=(Zombie){.state=Z_WALKING,.z=0};
    lan=(Lan){.role=LAN_HOST,.ready=1};
    capture(1); screen=PLAY;
    special_down(GLUT_KEY_SHIFT_L,0,0); key_down('W',0,0);
    for(int j=0;j<16;j++) simulation_step(LAN_TICK);
    assert(game.run_pose>.6f && game.sprint); display();
    special_up(GLUT_KEY_SHIFT_L,0,0); key_up('w',0,0);
    game.x=7; game.z=10; lan.members[1]=(LanMember){.active=1,.game=game,.player={.health=100}};
    lan.members[1].game.z=12;
    lan.peers[1].incoming=(LanInput){.yaw=-90,.interact=1};
    for(int j=0;j<45;j++) simulation_step(LAN_TICK);
    assert(game.fallen); display();
    yaw=game.yaw; float old_orbit=orbit_yaw;
    mouse_move(width/2+50,height/2+10);
    assert(orbit_yaw!=old_orbit && yaw==game.yaw);
    world.boxes[world.box_count++]=(Box){.x=7,.y=2,.z=enemies.zombies[MAX_ZOMBIES].rag_points[1].pos[2]+1,.sx=4,.sy=4,.sz=.1f,.solid=1};
    orbit_yaw=-90; orbit_pitch=0;
    display(); assert(orbit_distance<1 && glGetError()==GL_NO_ERROR);
    world.box_count--;
    for(int j=0;j<450 && game.fallen;j++) simulation_step(LAN_TICK);
    display(); assert(!game.fallen && !orbit_active && glGetError()==GL_NO_ERROR);
    world_load(&world,MAP_MANSION); enemies_init(&enemies,12);
    game_init(&game); game.fists=1; game.hybrid=H_MUSCLE; game.z=4; game.punch=.22f;
    for(int j=1;j<=3;j++) { game.combo=j; display(); assert(glGetError()==GL_NO_ERROR); }
    game.hybrid=H_SLIME;
    enemies.zombies[0]=(Zombie){.state=Z_WALKING,.z=1};
    melee_update(&enemies,&world,&game,NULL,0,LAN_TICK,0,1);
    assert(game.special==1); display(); assert(glGetError()==GL_NO_ERROR);
    world_hit(&world,9,1,0,9,0,0,.1f,9); display(); assert(glGetError()==GL_NO_ERROR);
    go_home(); screen=MULTIPLAYER;
    menu_click(width/2,height*435/600);
    assert(lan.versus && world.map==MAP_YARD && screen==TEAMS && lan.role==LAN_HOST);
    display(); key_down('3',0,0); simulation_step(LAN_TICK); confirm_side();
    assert(watching() && screen==PLAY); display();
    lan.ready=1; lan.members[1].active=1; lan.peers[1].incoming.choose=SIDE_RED;
    simulation_step(LAN_TICK); mouse_click(GLUT_LEFT_BUTTON,GLUT_DOWN,0,0);
    assert(follow==1); display(); key_down('m',0,0); assert(screen==TEAMS);
    menu_click(width*330/960,height*260/600); simulation_step(LAN_TICK); confirm_side();
    assert(screen==PLAY && !watching() && versus_live(&lan));
    key_down('z',0,0); assert(!enemies.spawning);
    display(); assert(glGetError()==GL_NO_ERROR);
    lan.ready=1;
    assert(action_for('f')=='f' && action_for('i')=='i');
    key_down('i',0,0); assert(screen==INVENTORY);
    display(); assert(glGetError()==GL_NO_ERROR);
    menu_click(width*300/960,height*360/600); assert(picked==SNIPER);
    menu_click(width*262/960,height*430/600); simulation_step(LAN_TICK);
    assert(game.belt[0]==SNIPER+1 && game.belt[3]==PISTOL+1);
    key_down('i',0,0); assert(screen==PLAY);
    key_down('1',0,0); key_up('1',0,0); simulation_step(LAN_TICK);
    assert(game.weapon==SNIPER && !scoped());
    mouse_click(GLUT_RIGHT_BUTTON,GLUT_DOWN,0,0);
    assert(scoped()); display(); assert(glGetError()==GL_NO_ERROR);
    mouse_click(GLUT_RIGHT_BUTTON,GLUT_UP,0,0); assert(!scoped());
    key_down('f',0,0); key_up('f',0,0); simulation_step(LAN_TICK);
    assert(game.fists && !scoped());
    key_down('f',0,0); key_up('f',0,0); simulation_step(LAN_TICK);
    assert(!game.fists && game.weapon==SNIPER);
    go_home(); assert(!lan.versus);
    FILE *old=settings_file("w");
    assert(old);
    fprintf(old,"135\n");
    for(int j=0;j<25;j++) fprintf(old,"%d\n",j==20?'f':j==21?'5':j==0?'k':bindings[j].action);
    fclose(old);
    load_sensitivity();
    assert(sensitivity==135 && action_for('k')=='w' && action_for('f')=='f' &&
           action_for('5')=='5' && action_for('i')=='i');
    for(int j=0;j<BIND_COUNT;j++) bindings[j].button=bindings[j].action;
    sensitivity=100; save_sensitivity();
    glutDestroyWindow(window);
    puts("OK: botao, Z, headshot, reset, QTE/tecla E, pausa, bloqueios, 6 fases GL e derrota.");
    return 0;
}
