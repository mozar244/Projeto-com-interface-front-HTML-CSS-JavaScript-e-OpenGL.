#ifndef VOXEL_H
#define VOXEL_H

#include <math.h>
#include <stdlib.h>

#define SIDE 64
#define HEIGHT 20
#define PI 3.14159265358979323846f

static unsigned char blocks[SIDE][HEIGHT][SIDE];

static unsigned char block(int x, int y, int z)
{
    if (x < 0 || x >= SIDE || y < 0 || y >= HEIGHT || z < 0 || z >= SIDE)
        return 0;
    return blocks[x][y][z];
}

static void generate_world(void)
{
    for (int x = 0; x < SIDE; ++x)
        for (int z = 0; z < SIDE; ++z) {
            int top = 6 + (int)(2.2f * sinf(x * .19f) + 2.4f * cosf(z * .14f)
                               + 1.2f * sinf((x + z) * .33f));
            for (int y = 0; y <= top; ++y)
                blocks[x][y][z] = y == top ? 1 : y >= top - 2 ? 2 : 3;
            if (x % 11 == 4 && z % 9 == 3 && x > 2 && z > 2 &&
                x < SIDE - 3 && z < SIDE - 3) {
                for (int y = 1; y <= 4; ++y)
                    blocks[x][top + y][z] = 4;
                for (int dx = -2; dx <= 2; ++dx)
                    for (int dz = -2; dz <= 2; ++dz)
                        for (int dy = 3; dy <= 5; ++dy)
                            if (abs(dx) + abs(dz) + (dy == 5) <= 3 &&
                                !blocks[x+dx][top+dy][z+dz])
                                blocks[x+dx][top+dy][z+dz] = 5;
            }
        }
}

static int overlaps_world(float x, float y, float z)
{
    if (x < .28f || z < .28f || x >= SIDE - .28f || z >= SIDE - .28f || y < 0)
        return 1;
    for (int i = (int)floorf(x-.28f); i <= (int)floorf(x+.28f); ++i)
        for (int j = (int)floorf(y); j <= (int)floorf(y+1.65f); ++j)
            for (int k = (int)floorf(z-.28f); k <= (int)floorf(z+.28f); ++k)
                if (block(i,j,k)) return 1;
    return 0;
}

static int step_player(float *x,float *y,float *z,float *velocity,
                       float dx,float dz,int jump,float dt)
{
    int grounded = overlaps_world(*x,*y-.045f,*z);
    if (jump && grounded && *velocity <= 0) *velocity = 8.3f;
    /* Apply vertical movement first so the feet can clear a ledge while advancing. */
    *velocity = fmaxf(-10, *velocity - 19*dt);
    float next_y = *y + *velocity*dt;
    if (!overlaps_world(*x,next_y,*z)) {
        *y = next_y;
    } else {
        float safe = *y;
        float blocked = next_y;
        for (int i=0;i<7;++i) {
            float mid = (safe+blocked)*.5f;
            if (overlaps_world(*x,mid,*z)) blocked = mid;
            else safe = mid;
        }
        *y = safe;
        *velocity = 0;
    }
    if (!overlaps_world(*x+dx,*y,*z)) *x += dx;
    if (!overlaps_world(*x,*y,*z+dz)) *z += dz;
    return overlaps_world(*x,*y-.045f,*z) && *velocity <= 0;
}

typedef struct { int x,y,z, px,py,pz; } Hit;

static int raycast(float x,float y,float z,float dx,float dy,float dz,float reach,Hit *hit)
{
    int cx=(int)floorf(x), cy=(int)floorf(y), cz=(int)floorf(z);
    int sx=dx<0?-1:1, sy=dy<0?-1:1, sz=dz<0?-1:1;
    float tx=dx==0?INFINITY:(cx+(sx>0)-x)/dx;
    float ty=dy==0?INFINITY:(cy+(sy>0)-y)/dy;
    float tz=dz==0?INFINITY:(cz+(sz>0)-z)/dz;
    while (fminf(tx,fminf(ty,tz)) <= reach) {
        hit->px=cx; hit->py=cy; hit->pz=cz;
        if (tx<=ty && tx<=tz) { cx+=sx; tx+=fabsf(1/dx); }
        else if (ty<=tz) { cy+=sy; ty+=fabsf(1/dy); }
        else { cz+=sz; tz+=fabsf(1/dz); }
        if (block(cx,cy,cz)) {
            hit->x=cx; hit->y=cy; hit->z=cz;
            return 1;
        }
    }
    return 0;
}
#endif
