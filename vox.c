#define WIN32_LEAN_AND_MEAN
#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "voxel.h"
#include "terrain_shader.h"

#define START_GAME (WM_APP+1)
#define SET_OPTION (WM_APP+2)
#define ORIGIN "127.0.0.1:8765"
static HWND window;
static HDC dc;
static HGLRC context;
static SOCKET server=INVALID_SOCKET;
static HANDLE server_thread;
static GLuint terrain, terrain_program;
static Hit target;
static int has_target, mining, grounded, jump_requested;
static float mining_time, mining_progress, arm_phase, arm_motion;
typedef struct { float x,y,z,vx,vy,vz,life; int kind; } Debris;
static Debris debris[32];
static unsigned int debris_cursor, random_state=17;
static int antialias=1, smooth=1, active, captured, third_person=1;
static int width=960, height=600, keys[256], edit, selected=1;
static float px=32.5f,py=12,pz=32.5f,yaw,pitch,velocity,clock_time,walk,move_amount;
static const GLfloat colors[][3]={
    {0,0,0},{.43f,.66f,.29f},{.51f,.36f,.25f},{.58f,.62f,.65f},
    {.46f,.30f,.17f},{.24f,.52f,.31f}
};
static const GLint corners[6][4][3]={
    {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    {{1,0,1},{1,0,0},{1,1,0},{1,1,1}},
    {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
    {{0,1,1},{1,1,1},{1,1,0},{0,1,0}},
    {{1,0,0},{0,0,0},{0,1,0},{1,1,0}},
    {{0,0,1},{1,0,1},{1,1,1},{0,1,1}}
};
static const GLint normals[6][3]={
    {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}
};

static float corner_light(int x,int y,int z,int face,int vertex)
{
    int origin[3]={x+normals[face][0],y+normals[face][1],z+normals[face][2]};
    int side[2][3]={{0}};
    int tangent=0;
    for (int axis=0;axis<3;++axis)
        if (!normals[face][axis])
            side[tangent++][axis]=corners[face][vertex][axis] ? 1 : -1;
    int a=block(origin[0]+side[0][0],origin[1]+side[0][1],origin[2]+side[0][2])!=0;
    int b=block(origin[0]+side[1][0],origin[1]+side[1][1],origin[2]+side[1][2])!=0;
    int c=block(origin[0]+side[0][0]+side[1][0],
                origin[1]+side[0][1]+side[1][1],
                origin[2]+side[0][2]+side[1][2])!=0;
    return 1-.12f*(a && b ? 3 : a+b+c);
}

static void mesh(void)
{
    if (!terrain) terrain=glGenLists(1);
    if (!terrain) return;
    glNewList(terrain,GL_COMPILE);
    glBegin(GL_QUADS);
    for (int x=0;x<SIDE;++x)
        for (int z=0;z<SIDE;++z)
            for (int y=0;y<HEIGHT;++y) {
                unsigned char kind=block(x,y,z);
                if (!kind) continue;
                for (int f=0;f<6;++f) {
                    if (block(x+normals[f][0],y+normals[f][1],z+normals[f][2])) continue;
                    unsigned int hash=(unsigned)x*9277u ^ (unsigned)y*5137u ^ (unsigned)z*12347u;
                    float tone=.87f+(hash%17)*.01f;
                    const float *c=colors[kind==1 && f!=3 ? 2 : kind];
                    glNormal3f((float)normals[f][0],(float)normals[f][1],(float)normals[f][2]);
                    glTexCoord1f((float)(kind==1 && normals[f][1]==0 ? 6 : kind));
                    for (int i=0;i<4;++i) {
                        float light=tone*(smooth ? corner_light(x,y,z,f,i) : 1);
                        glColor3f(c[0]*light,c[1]*light,c[2]*light);
                        glVertex3i(x+corners[f][i][0],y+corners[f][i][1],z+corners[f][i][2]);
                    }
                }
            }
    glEnd();
    glEndList();
}

static void box(float x,float y,float z,float w,float h,float d,float r,float g,float b)
{
    glColor3f(r,g,b);
    glBegin(GL_QUADS);
    for (int f=0;f<6;++f) {
        glNormal3f((float)normals[f][0],(float)normals[f][1],(float)normals[f][2]);
        for (int i=0;i<4;++i)
            glVertex3f(x+w*corners[f][i][0],y+h*corners[f][i][1],z+d*corners[f][i][2]);
    }
    glEnd();
}

static void avatar(void)
{
    float idle=grounded ? (1-move_amount)*(1-arm_motion) : 0, look=sinf(clock_time*.85f);
    float inspect=powf(fmaxf(0,sinf(clock_time*.74f)),6)*idle;
    glPushMatrix();
    glTranslatef(px,py,pz);
    glRotatef(-yaw*180/PI,0,1,0);
    box(-.24f,.62f,-.14f,.48f,.63f,.28f,.73f,.38f,.17f);
    box(-.20f,.62f,-.153f,.40f,.09f,.025f,.24f,.18f,.16f);
    for (int side=-1;side<=1;side+=2) {
        glPushMatrix();
        glTranslatef(side*.12f,.68f,0);
        glRotatef((grounded ? side*sinf(walk)*32*move_amount : side*17-9),1,0,0);
        box(-.10f,-.66f,-.10f,.20f,.66f,.20f,.23f,.39f,.47f);
        box(-.104f,-.68f,-.14f,.208f,.13f,.24f,.15f,.18f,.20f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(side*.32f,1.19f,0);
        glRotatef(side*(7+3*look*idle),0,0,1);
        glRotatef((grounded ? -side*sinf(walk)*28*move_amount : -24) +
                  (side==1 ? -70*inspect - arm_motion*(53+38*sinf(arm_phase)) : 0),1,0,0);
        box(-.08f,-.48f,-.09f,.16f,.50f,.18f,.85f,.52f,.25f);
        box(-.083f,-.54f,-.093f,.166f,.16f,.186f,.65f,.42f,.29f);
        glPopMatrix();
    }
    glTranslatef(0,1.25f,0);
    glRotatef(21*look*idle-35*inspect,0,1,0);
    glRotatef(-22*inspect,1,0,0);
    box(-.21f,0,-.19f,.42f,.38f,.38f,.68f,.45f,.32f);
    box(-.23f,.28f,-.21f,.46f,.12f,.43f,.27f,.45f,.39f);
    box(-.25f,.26f,-.27f,.50f,.035f,.49f,.27f,.45f,.39f);
    for(int side=-1;side<=1;side+=2)
        box(side*.095f-.027f,.18f,-.195f,.054f,.045f,.013f,.17f,.16f,.13f);
    glPopMatrix();
}

static float jitter(void)
{
    random_state=random_state*1664525u+1013904223u;
    return (float)(random_state>>8)/16777216.0f;
}

static void chips(Hit hit,int kind,int count,int burst)
{
    for (int i=0;i<count;++i) {
        Debris *d=&debris[debris_cursor++ % (sizeof debris/sizeof debris[0])];
        int nx=hit.px-hit.x,ny=hit.py-hit.y,nz=hit.pz-hit.z;
        d->x=hit.x+.5f+.56f*nx+(1-abs(nx))*(jitter()-.5f)*.55f;
        d->y=hit.y+.5f+.56f*ny+(1-abs(ny))*(jitter()-.5f)*.55f;
        d->z=hit.z+.5f+.56f*nz+(1-abs(nz))*(jitter()-.5f)*.55f;
        d->vx=(jitter()-.5f)*3+(hit.px-hit.x)*1.1f;
        d->vy=1.7f+jitter()*2;
        d->vz=(jitter()-.5f)*3+(hit.pz-hit.z)*1.1f;
        d->life=(burst ? .39f : .18f)+jitter()*.22f;
        d->kind=kind;
    }
}

static void update_chips(float dt)
{
    for (size_t i=0;i<sizeof debris/sizeof debris[0];++i) {
        Debris *d=&debris[i];
        if (d->life<=0) continue;
        d->life-=dt;
        d->vy-=11*dt;
        d->x+=d->vx*dt; d->y+=d->vy*dt; d->z+=d->vz*dt;
        if (block((int)floorf(d->x),(int)floorf(d->y),(int)floorf(d->z)))
            d->life=0;
    }
}

static void draw_chips(void)
{
    for (size_t i=0;i<sizeof debris/sizeof debris[0];++i) {
        const Debris *d=&debris[i];
        if (d->life<=0) continue;
        const float *color=colors[d->kind];
        float size=fminf(.12f,.04f+d->life*.16f);
        box(d->x,d->y,d->z,size,size,size,color[0],color[1],color[2]);
    }
}

static void face_point(int f,float u,float v)
{
    float xyz[3]={(float)target.x,(float)target.y,(float)target.z};
    for (int i=0;i<3;++i)
        xyz[i]+=corners[f][0][i]+.003f*normals[f][i]+
                u*(corners[f][1][i]-corners[f][0][i])+
                v*(corners[f][3][i]-corners[f][0][i]);
    glVertex3fv(xyz);
}

static void draw_target(void)
{
    if (!has_target) return;
    int f=0;
    while (f<6 && (normals[f][0]!=target.px-target.x ||
                   normals[f][1]!=target.py-target.y ||
                   normals[f][2]!=target.pz-target.z)) ++f;
    if (f==6) return;
    glDisable(GL_LIGHTING);
    glColor4f(.09f,.11f,.09f,.78f);
    glBegin(GL_LINE_LOOP);
    face_point(f,.016f,.016f); face_point(f,.984f,.016f);
    face_point(f,.984f,.984f); face_point(f,.016f,.984f);
    glEnd();
    const float points[][2]={{.50f,.51f},{.36f,.65f},{.25f,.61f},{.13f,.84f},
        {.68f,.66f},{.74f,.84f},{.63f,.97f},{.65f,.33f},{.86f,.25f},{.99f,.39f},
        {.36f,.30f},{.20f,.26f},{.10f,.06f},{.47f,.13f},{.52f,.02f}};
    const int edges[][2]={{0,1},{0,4},{0,7},{0,10},{1,2},{4,5},{7,8},{10,11},
                         {10,13},{2,3},{5,6},{8,9},{11,12},{13,14}};
    int count=mining_progress>0 ? (int)(2+mining_progress*12) : 0;
    glColor4f(.08f,.06f,.04f,.91f);
    glBegin(GL_LINES);
    for (int i=0;i<count;++i)
        for (int j=0;j<2;++j) {
            const float *point=points[edges[i][j]];
            face_point(f,point[0],point[1]);
        }
    glEnd();
}

static void first_person_arm(void)
{
    if (arm_motion<.015f) return;
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_FOG);
    glEnable(GL_LIGHTING);
    glLoadIdentity();
    glTranslatef(.30f,-.28f,-.66f);
    glRotatef(-18-38*arm_motion*(.55f+.45f*sinf(arm_phase)),1,0,0);
    glRotatef(-19,0,0,1);
    box(-.068f,-.23f,-.055f,.136f,.22f,.13f,.80f,.45f,.21f);
    box(-.067f,-.03f,-.056f,.134f,.125f,.13f,.70f,.49f,.30f);
}

static void disc(float x,float y,float radius)
{
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x,y);
    for(int i=0;i<=40;++i) {
        float a=2*PI*i/40;
        glVertex2f(x+radius*cosf(a),y+radius*sinf(a));
    }
    glEnd();
}

static void sky_and_hud(int hud)
{
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0,width,0,height,-1,1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    if (!hud) {
        glShadeModel(GL_SMOOTH);
        glBegin(GL_QUADS);
        glColor3f(.78f,.87f,.78f); glVertex2i(0,0); glVertex2i(width,0);
        glColor3f(.35f,.65f,.75f); glVertex2i(width,height); glVertex2i(0,height);
        glEnd();
        glColor3f(1,.87f,.54f);
        float view_yaw = yaw + (third_person == 2 ? PI : 0.0f);
float view_pitch = third_person == 2 ? pitch : -pitch;
const float sun_x = -.46f, sun_y = .79f, sun_z = -.40f;

float eye_x = cosf(view_yaw)*sun_x + sinf(view_yaw)*sun_z;
float rotated_z = -sinf(view_yaw)*sun_x + cosf(view_yaw)*sun_z;
float eye_y = cosf(view_pitch)*sun_y - sinf(view_pitch)*rotated_z;
float depth = -(sinf(view_pitch)*sun_y + cosf(view_pitch)*rotated_z);

if (depth > .05f) {
    float focal = .5f*height / tanf(35.0f*PI/180.0f);
    disc(.5f*width + focal*eye_x/depth,
         .5f*height + focal*eye_y/depth,
         .055f*height);
}
    } else {
        glColor3f(1,1,1);
        if (antialias) glEnable(GL_LINE_SMOOTH);
        glBegin(GL_LINES);
        glVertex2i(width/2-7,height/2); glVertex2i(width/2+7,height/2);
        glVertex2i(width/2,height/2-7); glVertex2i(width/2,height/2+7);
        glEnd();
        glDisable(GL_LINE_SMOOTH);
        for (int i=1;i<=3;++i) {
            int x=width/2-64+(i-1)*45;
            glColor3f(.09f,.13f,.14f);
            glRecti(x,19,x+38,57);
            glColor3fv(colors[i]);
            glRecti(x+5,24,x+33,52);
            if (i==selected) {
                glColor3f(1,.94f,.68f);
                glBegin(GL_LINE_LOOP);
                glVertex2i(x,19); glVertex2i(x+38,19);
                glVertex2i(x+38,57); glVertex2i(x,57);
                glEnd();
            }
        }
    }
}

static void direction(float *x,float *y,float *z)
{
    *x=sinf(yaw)*cosf(pitch);
    *y=sinf(pitch);
    *z=-cosf(yaw)*cosf(pitch);
}

static void camera(float *x,float *y,float *z)
{
    float dx,dy,dz;
    direction(&dx,&dy,&dz);
    *x=px; *y=py+1.48f; *z=pz;
    if (!third_person) return;
    if (third_person==2) { dx=-dx; dy=-dy; dz=-dz; }
    float lift=third_person==2 ? .13f : .48f;
    if (!block((int)floorf(px),(int)floorf(*y+lift),(int)floorf(pz))) *y+=lift;
    float eye=*y;
    for (float d=.14f;d<=4.2f;d+=.14f) {
        float cx=px-d*dx, cy=eye-d*dy, cz=pz-d*dz;
        if (block((int)floorf(cx),(int)floorf(cy),(int)floorf(cz))) break;
        *x=cx; *y=cy; *z=cz;
    }
}

static void render(void)
{
    float cx,cy,cz;
    const GLfloat light[]={-.45f,.82f,-.35f,0}, ambient[]={.48f,.48f,.49f,1};
    const GLfloat fog[]={.69f,.81f,.77f,1};
    glViewport(0,0,width,height);
    glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    sky_and_hud(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE,GL_LINEAR);
    glFogfv(GL_FOG_COLOR,fog);
    glFogf(GL_FOG_START,25);
    glFogf(GL_FOG_END,58);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT,ambient);
    glShadeModel(smooth?GL_SMOOTH:GL_FLAT);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    double top=.08*tan(35*PI/180), right=top*width/height;
    glFrustum(-right,right,-top,top,.08,85);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    camera(&cx,&cy,&cz);
    glRotatef((third_person==2?pitch:-pitch)*180/PI,1,0,0);
    glRotatef(yaw*180/PI+(third_person==2?180:0),0,1,0);
    glTranslatef(-cx,-cy,-cz);
    glLightfv(GL_LIGHT0,GL_POSITION,light);
    glEnable(GL_CULL_FACE);
    if (terrain_program) pglUseProgram(terrain_program);
    glCallList(terrain);
    if (terrain_program) pglUseProgram(0);
    draw_chips();
    if(third_person && hypotf(hypotf(cx-px,cz-pz),cy-py-1.48f)>.60f)
        avatar();
    draw_target();
    if (!third_person) first_person_arm();
    glDisable(GL_CULL_FACE);
    sky_and_hud(1);
    SwapBuffers(dc);
}

static void capture(int on)
{
    if (captured==on) return;
    captured=on;
    ShowCursor(!on);
    if (on) {
        POINT p={width/2,height/2};
        ClientToScreen(window,&p);
        SetCursorPos(p.x,p.y);
    } else {
        memset(keys,0,sizeof keys);
        jump_requested=mining=has_target=0;
        mining_progress=mining_time=arm_motion=0;
    }
    edit=0;
}

static void update(float dt)
{
    clock_time+=dt;
    if (!captured) return;
    POINT center={width/2,height/2}, mouse;
    ClientToScreen(window,&center);
    if (GetCursorPos(&mouse) && (mouse.x!=center.x || mouse.y!=center.y)) {
        yaw+=(mouse.x-center.x)*.0027f;
        pitch=fmaxf(-1.48f,fminf(1.48f,pitch-(mouse.y-center.y)*.0027f));
        SetCursorPos(center.x,center.y);
    }
    float forward=(float)(keys['W']-keys['S']), side=(float)(keys['D']-keys['A']);
    move_amount=(forward!=0 || side!=0) ? 1 : 0;
    float speed=4*dt/(forward && side ? 1.4142f : 1);
    float dx=(sinf(yaw)*forward+cosf(yaw)*side)*speed;
    float dz=(-cosf(yaw)*forward+sinf(yaw)*side)*speed;
    grounded=step_player(&px,&py,&pz,&velocity,dx,dz,jump_requested,dt);
    jump_requested=0;
    if(move_amount && grounded) walk+=dt*12;
    update_chips(dt);

    float rx,ry,rz,cx,cy,cz;
    Hit hit={0};
    direction(&rx,&ry,&rz);
    camera(&cx,&cy,&cz);
    has_target=third_person!=2 && raycast(cx,cy,cz,rx,ry,rz,third_person ? 10.2f : 6,&hit)
        && hypotf(hypotf(hit.x+.5f-px,hit.z+.5f-pz),hit.y+.5f-(py+1.48f))<6;
    int striking=has_target && mining && hit.y>0;
    arm_motion=fmaxf(0,fminf(1,arm_motion+(striking ? 13 : -9)*dt));
    arm_phase=striking ? arm_phase+dt*22 : 0;
    if (!striking || hit.x!=target.x || hit.y!=target.y || hit.z!=target.z) {
        mining_time=0;
        mining_progress=0;
    }
    if (has_target) {
        target=hit;
        if (edit && hit.px>=0 && hit.px<SIDE && hit.pz>=0 && hit.pz<SIDE &&
            hit.py>0 && hit.py<HEIGHT && !block(hit.px,hit.py,hit.pz)) {
            blocks[hit.px][hit.py][hit.pz]=(unsigned char)selected;
            if (overlaps_world(px,py,pz)) blocks[hit.px][hit.py][hit.pz]=0;
            else mesh();
        } else if (striking) {
            const float duration[]={0,.54f,.48f,1.05f,.83f,.33f};
            int kind=block(hit.x,hit.y,hit.z);
            float previous=mining_time;
            mining_time+=dt;
            mining_progress=fminf(1,mining_time/duration[kind]);
            if (mining_time>=duration[kind]) {
                chips(hit,kind,18,1);
                blocks[hit.x][hit.y][hit.z]=0;
                mining_time=mining_progress=0;
                has_target=0;
                mesh();
            } else if ((int)(previous*9)!=(int)(mining_time*9)) chips(hit,kind,2,0);
        }
    }
    edit=0;
}

static int send_all(SOCKET client,const char *data,int length)
{
    while (length>0) {
        int n=send(client,data,length,0);
        if (n<=0) return 0;
        data+=n;
        length-=n;
    }
    return 1;
}

static int headers(SOCKET client,const char *status,const char *type,long length)
{
    char response[512];
    int n=snprintf(response,sizeof response,
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %ld\r\n"
        "Connection: close\r\nCache-Control: no-store\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "Content-Security-Policy: default-src 'self'; frame-ancestors 'none'\r\n\r\n",
        status,type,length);
    return send_all(client,response,n);
}

static void reply(SOCKET client,const char *status,const char *json)
{
    int length=(int)strlen(json);
    if (headers(client,status,"application/json",length)) send_all(client,json,length);
}

static void serve_file(SOCKET client,const char *name,const char *type)
{
    FILE *file=fopen(name,"rb");
    if (!file) { reply(client,"404 Not Found","{\"error\":\"Arquivo ausente\"}"); return; }
    char buffer[4096];
    fseek(file,0,SEEK_END);
    long size=ftell(file);
    rewind(file);
    if (size>=0 && headers(client,"200 OK",type,size)) {
        size_t n;
        while ((n=fread(buffer,1,sizeof buffer,file))>0)
            if (!send_all(client,buffer,(int)n)) break;
    }
    fclose(file);
}

static int has_header(const char *request,const char *header)
{
    const char *line=strstr(request,"\r\n");
    size_t length=strlen(header);
    while (line && line[2] && line[2]!='\r') {
        line+=2;
        const char *end=strstr(line,"\r\n");
        if (!end) return 0;
        if ((size_t)(end-line)==length && _strnicmp(line,header,length)==0) return 1;
        line=end;
    }
    return 0;
}

static void request(SOCKET client)
{
    /* This copy belongs to the HTTP thread and tracks commands it accepted. */
    static int requested_smooth=1, requested_aa=1;
    char buffer[4096]={0}, method[8], path[128];
    int used=0;
    DWORD timeout=300;
    setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,(const char *)&timeout,sizeof timeout);
    setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,(const char *)&timeout,sizeof timeout);
    ULONGLONG deadline=GetTickCount64()+650;
    while (!strstr(buffer,"\r\n\r\n") && used<(int)sizeof buffer-1 &&
           GetTickCount64()<deadline) {
        int n=recv(client,buffer+used,(int)sizeof buffer-1-used,0);
        if (n<=0) return;
        used+=n;
        buffer[used]=0;
    }
    if (!strstr(buffer,"\r\n\r\n") || sscanf(buffer,"%7s %127s",method,path)!=2 ||
        !has_header(buffer,"Host: " ORIGIN)) {
        reply(client,"400 Bad Request","{}");
        return;
    }
    if (!strcmp(method,"GET") && !strcmp(path,"/"))
        serve_file(client,"web/index.html","text/html; charset=utf-8");
    else if (!strcmp(method,"GET") && !strcmp(path,"/style.css"))
        serve_file(client,"web/style.css","text/css; charset=utf-8");
    else if (!strcmp(method,"GET") && !strcmp(path,"/menu.js"))
        serve_file(client,"web/menu.js","text/javascript; charset=utf-8");
    else if (!strcmp(method,"GET") && !strcmp(path,"/api/opcoes")) {
        char state[32];
        snprintf(state,sizeof state,"{\"suave\":%d,\"aa\":%d}",requested_smooth,requested_aa);
        reply(client,"200 OK",state);
    } else if (!strcmp(method,"POST") && has_header(buffer,"X-Vale-Voxel: 1")) {
        UINT message=START_GAME;
        WPARAM value=0;
        if (strcmp(path,"/api/jogar")) {
            message=SET_OPTION;
            if (!strcmp(path,"/api/opcoes/suave/0")) value=0;
            else if (!strcmp(path,"/api/opcoes/suave/1")) value=1;
            else if (!strcmp(path,"/api/opcoes/aa/0")) value=2;
            else if (!strcmp(path,"/api/opcoes/aa/1")) value=3;
            else { reply(client,"404 Not Found","{}"); return; }
        }
        if (PostMessageA(window,message,value,0)) {
            if (message==SET_OPTION) {
                if (value<2) requested_smooth=(int)value;
                else requested_aa=(int)value-2;
            }
            reply(client,"202 Accepted","{\"aceito\":true}");
        } else reply(client,"503 Service Unavailable","{}");
    } else reply(client,"404 Not Found","{}");
}

static volatile LONG running=1;

static DWORD WINAPI serve(LPVOID unused)
{
    (void)unused;
    while (InterlockedCompareExchange(&running,1,1)) {
        fd_set ready;
        struct timeval delay={0,150000};
        FD_ZERO(&ready);
        FD_SET(server,&ready);
        if (select(0,&ready,NULL,NULL,&delay)<=0) continue;
        SOCKET client=accept(server,NULL,NULL);
        if (client==INVALID_SOCKET) continue;
        request(client);
        closesocket(client);
    }
    return 0;
}

static int start_api(void)
{
    SOCKADDR_IN local={0};
    local.sin_family=AF_INET;
    local.sin_port=htons(8765);
    local.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    server=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if (server==INVALID_SOCKET || bind(server,(SOCKADDR *)&local,sizeof local) ||
        listen(server,8)) return 0;
    server_thread=CreateThread(NULL,0,serve,NULL,0,NULL);
    return server_thread!=NULL;
}

static LRESULT CALLBACK events(HWND hwnd,UINT msg,WPARAM w,LPARAM l)
{
    switch(msg) {
    case WM_SIZE:
        width=LOWORD(l)>0?LOWORD(l):1;
        height=HIWORD(l)>0?HIWORD(l):1;
        return 0;
    case START_GAME:
        active=1;
        ShowWindow(hwnd,SW_RESTORE);
        SetForegroundWindow(hwnd);
        if (GetForegroundWindow()==hwnd) capture(1);
        return 0;
    case SET_OPTION:
        if (w<2) { smooth=(int)w; mesh(); }
        else antialias=(int)w-2;
        return 0;
    case WM_KILLFOCUS:
        capture(0);
        move_amount=0;
        return 0;
    case WM_KEYDOWN:
        if (w==VK_ESCAPE) {
            capture(0);
            move_amount=0;
            active=0;
            ShowWindow(hwnd,SW_HIDE);
            ShellExecuteA(NULL,"open","http://" ORIGIN "/",NULL,NULL,SW_SHOWNORMAL);
            return 0;
        }
        if (captured) {
            if (w==VK_SPACE && !(l&(1L<<30))) jump_requested=1;
            if (w=='V' && !(l&(1L<<30))) third_person=(third_person+1)%3;
            if (w>='1' && w<='3') selected=(int)(w-'0');
            if (w<256) keys[w]=1;
        }
        return 0;
    case WM_KEYUP:
        if (w<256) keys[w]=0;
        return 0;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        if (!captured) capture(1);
        else if (msg==WM_LBUTTONDOWN) mining=1;
        else edit=1;
        return 0;
    case WM_LBUTTONUP:
        mining=0;
        mining_time=mining_progress=0;
        return 0;
    case WM_CLOSE:
        capture(0);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd,msg,w,l);
}

static int setup_gl(void)
{
    PIXELFORMATDESCRIPTOR format={0};
    format.nSize=sizeof format;
    format.nVersion=1;
    format.dwFlags=PFD_DRAW_TO_WINDOW|PFD_SUPPORT_OPENGL|PFD_DOUBLEBUFFER;
    format.iPixelType=PFD_TYPE_RGBA;
    format.cColorBits=24;
    format.cDepthBits=24;
    format.iLayerType=PFD_MAIN_PLANE;
    dc=GetDC(window);
    int pixel=ChoosePixelFormat(dc,&format);
    if (!pixel || !SetPixelFormat(dc,pixel,&format)) return 0;
    context=wglCreateContext(dc);
    if (!context || !wglMakeCurrent(dc,context)) return 0;
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    terrain_program=make_terrain_program();
    printf("OpenGL %s | %s\n", (const char *)glGetString(GL_VERSION),
           terrain_program ? "Terreno GLSL 1.20" : "Renderizador de compatibilidade");
    generate_world();
    while (overlaps_world(px,py,pz)) py+=1;
    mesh();
    return terrain!=0;
}

int main(void)
{
    wchar_t executable[32768];
    DWORD length=GetModuleFileNameW(NULL,executable,ARRAYSIZE(executable));
    wchar_t *separator=length>0 && length<ARRAYSIZE(executable)
        ? wcsrchr(executable,L'\\') : NULL;
    if (separator) {
        separator[1]=L'\0';
        if (!SetCurrentDirectoryW(executable)) return 1;
    } else return 1;
    WNDCLASSA cls={0};
    cls.style=CS_OWNDC;
    cls.lpfnWndProc=events;
    cls.hInstance=GetModuleHandleA(NULL);
    cls.hCursor=LoadCursor(NULL,IDC_ARROW);
    cls.lpszClassName="ValeVoxel";
    if (!RegisterClassA(&cls)) return 1;
    window=CreateWindowA(cls.lpszClassName,"Vale Voxel | WASD - mouse - V camera - ESC menu",
        WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,960,600,NULL,NULL,cls.hInstance,NULL);
    if (!window || !setup_gl()) {
        MessageBoxA(NULL,"Falha ao inicializar o OpenGL.","Vale Voxel",MB_ICONERROR);
        return 1;
    }
    WSADATA network;
    if (WSAStartup(MAKEWORD(2,2),&network) || !start_api()) {
        MessageBoxA(NULL,"A API local nao iniciou. Verifique se a porta 8765 esta livre.",
                    "Vale Voxel",MB_ICONERROR);
        return 1;
    }
    printf("Menu: http://" ORIGIN "/\nFeche este console para encerrar.\n");
    ShellExecuteA(NULL,"open","http://" ORIGIN "/",NULL,NULL,SW_SHOWNORMAL);
    LARGE_INTEGER frequency,prev,now;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&prev);
    MSG message;
    for (;;) {
        while (PeekMessageA(&message,NULL,0,0,PM_REMOVE)) {
            if (message.message==WM_QUIT) goto done;
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (!active || IsIconic(window)) {
            WaitMessage();
            QueryPerformanceCounter(&prev);
            continue;
        }
        QueryPerformanceCounter(&now);
        double dt=(double)(now.QuadPart-prev.QuadPart)/frequency.QuadPart;
        if (dt<1.0/60) { Sleep(1); continue; }
        prev=now;
        update((float)fmin(dt,.034));
        render();
    }
done:
    InterlockedExchange(&running,0);
    WaitForSingleObject(server_thread,INFINITE);
    CloseHandle(server_thread);
    closesocket(server);
    WSACleanup();
    if (terrain_program) pglDeleteProgram(terrain_program);
    glDeleteLists(terrain,1);
    wglMakeCurrent(NULL,NULL);
    wglDeleteContext(context);
    ReleaseDC(window,dc);
    DestroyWindow(window);
    return 0;
}
