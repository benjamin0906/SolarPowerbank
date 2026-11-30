/*
 * Screensaver.c
 *
 *  Created on: 2026. nov. 24.
 *      Author: Benjamin
 */

#include "types.h"
#include "OLED_Driver.h"
#include "main.h"

typedef struct sVector
{
    int16 x;
    int16 y;
    uint16 lengthQ8;
} dtVector;

typedef struct sDirDesc
{
    int8 drift;
    uint8 pos;
    uint16 next_time;
    uint32 timestamp;
    uint8 pos_prev;
} dtDirDesc;

typedef struct sVect
{
    dtDirDesc vertical;
    dtDirDesc horizontal;
} dtObjDesc;

static uint32 Timestamp;
const static uint8 graph[4] = {0x06, 0x09, 0x09, 0x06};
static uint16 next_time;

dtObjDesc objs[3] = {
        {.vertical = {.drift = 10, .pos = 0, .next_time = 0, .timestamp = 0}, .horizontal = {.drift = 20, .pos = 10, .next_time = 0, .timestamp = 0}},
        {.vertical = {.drift = -10, .pos = 0, .next_time = 0, .timestamp = 0}, .horizontal = {.drift = 20, .pos = 0, .next_time = 0, .timestamp = 0}},
        {.vertical = {.drift = 5, .pos = 30, .next_time = 0, .timestamp = 0}, .horizontal = {.drift = 20, .pos = 0, .next_time = 0, .timestamp = 0}},
        //{.vertical = -10, .horizontal = 20, .vertical_pos = 0, .horizontal_pos = 0},
        //{.vertical = 5, .horizontal = 30, .vertical_pos = 30, .horizontal_pos = 0},
};

uint8 abs(int8 value)
{
    if(value < 0) value *= -1;
    return value;
}

void Screensaver_Init(void)
{
    uint8 i;
    for(i = 0; i < 3; i++)
    {
        objs[i].vertical.timestamp = SysTime();
        objs[i].horizontal.timestamp = SysTime();
        objs[i].horizontal.next_time = 1000 / abs(objs[i].horizontal.drift);
        objs[i].vertical.next_time = 1000 / abs(objs[i].vertical.drift);
    }
}

uint16 SquaredDistance(uint8 v1, uint8 h1, uint8 v2, uint8 h2)
{
    uint16 ret = 0;
    int32 t = v1 - v2;
    t *= t;
    ret += t;

    t = h1 - h2;
    t *= t;

    ret += t;
    return ret;
}

uint16 fixSqrt(uint32 value)
{
    uint8 i = 0;
    uint32 x = value;
    for(i = 0; i < 16; i++)
    {
        x = (x + (value / x)) >> 1;
    }
    return x;
}

void ObjCollisionHandler(dtObjDesc *list, uint8 length)
{
    uint8 i;
    for(i = 1; i < length; i++)
    {
        volatile dtVector cc_prev = {0,0,0};
        volatile dtVector cc = {0,0,0};

        cc.x = list[i].horizontal.pos - (list[0].horizontal.pos);
        cc.y = list[i].vertical.pos - (list[0].vertical.pos);
        cc.lengthQ8 = fixSqrt(((uint32)cc.x*(uint32)cc.x + (uint32)cc.y*(uint32)cc.y) << 16);

        cc_prev.x = list[i].horizontal.pos_prev - (list[0].horizontal.pos_prev);
        cc_prev.y = list[i].vertical.pos_prev - (list[0].vertical.pos_prev);
        cc_prev.lengthQ8 = fixSqrt(((uint32)cc_prev.x*(uint32)cc_prev.x + (uint32)cc_prev.y*(uint32)cc_prev.y) << 16);

        if((cc.lengthQ8 <= (4 << 8)) && (cc.lengthQ8 < cc_prev.lengthQ8))
        {
            int16 t;
            volatile int16 nXQ8;
            volatile int16 nYQ8;
            volatile int16 tXQ8;
            volatile int16 tYQ8;
            volatile int16 v1_nominal;
            volatile int16 v1_tangential;
            volatile int16 v2_nominal;
            volatile int16 v2_tangential;

            nXQ8 = ((int32)cc.x << 16) / cc.lengthQ8;
            nYQ8 = ((int32)cc.y << 16) / cc.lengthQ8;

            tXQ8 = ((int32)(cc.y * -1) << 16) / cc.lengthQ8;
            tYQ8 = ((int32)cc.x << 16) / cc.lengthQ8;

            v1_nominal = ((int16)list[0].horizontal.drift * nXQ8) + ((int16)list[0].vertical.drift * nYQ8);
            v1_tangential = ((int16)list[0].horizontal.drift * tXQ8) + ((int16)list[0].vertical.drift * tYQ8);

            v2_nominal = ((int16)list[i].horizontal.drift * nXQ8) + ((int16)list[i].vertical.drift * nYQ8);
            v2_tangential = ((int16)list[i].horizontal.drift * tXQ8) + ((int16)list[i].vertical.drift * tYQ8);

            t = v1_nominal;
            v1_nominal = v2_nominal;
            v2_nominal = t;

            int32 vx = ((int32)(v1_nominal * nYQ8) + (v1_tangential * tYQ8));
            int32 vy = ((int32)(v1_nominal * nXQ8) + (v1_tangential * tXQ8));

            vx += 0x8000u;
            vy += 0x8000u;

            list[0].vertical.drift = vx >> 16;
            list[0].horizontal.drift = vy >> 16;

            vx = ((int32)(v2_nominal * nYQ8) + (v2_tangential * tYQ8));
            vy = ((int32)(v2_nominal * nXQ8) + (v2_tangential * tXQ8));

            vx += 0x8000u;
            vy += 0x8000u;

            list[i].vertical.drift = vx >> 16;
            list[i].horizontal.drift = vy >> 16;

            if(list[0].horizontal.drift != 0)
            {
                list[0].horizontal.next_time = 1000 / abs(list[0].horizontal.drift);
            }
            else
            {
                list[0].horizontal.next_time = 0xFFFF;
            }
            if(list[0].vertical.drift != 0)
            {
                list[0].vertical.next_time = 1000 / abs(list[0].vertical.drift);
            }
            else
            {
                list[0].vertical.next_time = 0xFFFF;
            }
            if(list[i].horizontal.drift != 0)
            {
                list[i].horizontal.next_time = 1000 / abs(list[i].horizontal.drift);
            }
            else
            {
                list[i].horizontal.next_time = 0xFFFF;
            }
            if(list[i].vertical.drift != 0)
            {
                list[i].vertical.next_time = 1000 / abs(list[i].vertical.drift);
            }
            else
            {
                list[i].vertical.next_time = 0xFFFF;
            }
            list[0].horizontal.timestamp = SysTime();
            list[0].vertical.timestamp = SysTime();
            list[i].horizontal.timestamp = SysTime();
            list[i].vertical.timestamp = SysTime();
        }
    }
}

void DirectionHandler(dtDirDesc *desc, uint8 limit)
{
    if(TimePassed(desc->timestamp, desc->next_time))
    {
        volatile int16 diff;

        diff = 0;

        if(((desc->pos + 4) >= limit))
        {
            if(desc->drift > 0)
            {
                desc->drift *= -1;
            }
        }
        else if(desc->pos == 0)
        {
            if(desc->drift < 0)
            {
                desc->drift *= -1;
            }
        }

        if(desc->drift > 0)
        {
            diff = 1;
        }
        if(desc->drift < 0)
        {
            diff = -1;
        }

        //desc->pos_prev = desc->pos;
        desc->pos = (int16)desc->pos + diff;

        if(desc->drift != 0)
        {
            desc->next_time = 1000 / abs(desc->drift);
        }
        else
        {
            desc->next_time = 0xFFFF;
        }

        desc->timestamp = SysTime();


    }
}

void Screensaver_Runnable(void)
{
    volatile uint8 i;

    OLED_Driver_ClearBuffer();

    for(i = 0; i < (sizeof(objs)/sizeof(objs[0])); i++)
    {
        DirectionHandler(&objs[i].horizontal, 127);
        DirectionHandler(&objs[i].vertical, 63);
        OLED_Driver_CopyArrayToBuf(objs[i].vertical.pos, objs[i].horizontal.pos, graph, 4, 4);
        ObjCollisionHandler(&objs[i], (sizeof(objs)/sizeof(objs[0])) - i);

    }
    for(i = 0; i<(sizeof(objs)/sizeof(objs[0])); i++)
    {
        if(objs[i].vertical.pos_prev != objs[i].vertical.pos)
        {
            objs[i].vertical.pos_prev = objs[i].vertical.pos;
        }
        if(objs[i].horizontal.pos_prev != objs[i].horizontal.pos)
        {
            objs[i].horizontal.pos_prev = objs[i].horizontal.pos;
        }
    }
}
