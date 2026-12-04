#pragma once

#include <cstdint>

enum PACK_TYPE
{
    x82 = 0x82,
    x67 = 0x67,
    x70 = 0x70,
    x64 = 0x64,
    xE4 = 0xE4,
    xA5 = 0xA5,
    xA8 = 0xA8,
    x10F = 0x10F,
    x1F4 = 0x1F4,
    x1B5 = 0x1B5,
    x1FD = 0x1FD,
    x211 = 0x211,
    x227 = 0x227,
    x38B = 0x38B,
    x38D = 0x38D,
    x38F = 0x38F,
    x3B4 = 0x3B4,
    x4E8A = 0x4E8A,
    x358A = 0x358A,
    x6F = 0x6F,
	x7A = 0x7A,
	x7B = 0x7B,
	x13C = 0x13C,
    x13F = 0x13F,
	x320 = 0x320,
	x6EFC = 0x6EFC,
	x1A5 = 0x1A5,
    x1A4 = 0x1A4,
    x235 = 0x235,
};

#pragma pack(push, 1)
struct Pack82 {
    uint8_t header[4];

    uint32_t newItem;
    uint8_t newEquip;

    uint32_t oldItem1;
    uint8_t oldEquip1;

    uint32_t oldItem2;
    uint8_t oldEquip2;
};

struct Pack64 {
    uint32_t item;
    uint8_t pad1[8];
    uint8_t isEq;
    uint32_t time;
    uint8_t pad2[6];
};


struct Gem {
    uint32_t type;  
    uint32_t code;  
};

struct PackE4 {
    uint32_t carCode;       
    uint32_t gemCapacity;    
    Gem      gems[5];        
};


struct Pack10F
{
    uint32_t qq;   // 0x00
    uint32_t gcar; // 0x04
    uint32_t unk1; // 0x08

    uint8_t fixed1[16] = {
        0x00, 0x78, 0x00, 0x00,
        0x1D, 0x00, 0x1D, 0x00,
        0x1D, 0x00, 0x1D, 0x00,
        0x00, 0x00, 0x00, 0x00 
    };
    uint32_t head;  // 0x1C
    uint32_t tail;  // 0x20
    uint32_t flank; // 0x24
    uint32_t tire;  // 0x28
    uint8_t fixed2[8] = {

        0x03, 0x03, 0x03, 0x03,
        0x0A, 0x0A, 0x0A, 0x0A  
    };
    uint8_t fixed3[12] = {
        0x28, 0x00, 0x28, 0x00, 
        0x00, 0x00, 0x1D, 0x00, 
        0x1D, 0x00, 0x0A, 0x00 
    };
    uint32_t skinLevelCode;    // 0x44
    uint32_t unk2; // 0x34
    uint8_t skinPct = 0x0A;    // 0x48 
    uint32_t skinCode;         // 0x49
    uint32_t skinLevel;        // 0x4D
    uint8_t terminator = 0x00; // 0x51
    uint8_t fixed4[8] = {
        0x00, 0x00,
        0x00, 0x00,
        0x00, 0x00,
        0x00,0x00
    };
};

#pragma pack(pop)
