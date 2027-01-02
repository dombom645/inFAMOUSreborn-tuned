/* local (2027-01-01): which parts of each job program are instructions only.
 *
 * The dispatcher copies the whole program into the local store before a job whose predecessor used another one: 10-110 KB,
 * thousands of times a second. Our compiled code never reads the instructions, so pm_prog_load (pm_main.h) leaves them out
 * and copies the rest: header, the address tables and constants between functions, functions nothing leads to, the data
 * at the end. Found by following every branch, address table and function address from the entry point on;
 * checked by running recorded jobs with rubbish in those places.
 * Row: first 16 bytes, size, number of left-out stretches, index of the first; stretch: first piece, end (128 bytes each). */
#pragma once
typedef struct { uint32_t sig[4], size; uint16_t n, at; } pm_prog_row;
static const uint16_t PM_PROG_OUT[][2] = {
    {4,157}, {4,204}, {4,69}, {70,88}, {90,111}, {112,391}, {4,83}, {112,287}, {289,318}, {329,372}, {373,382}, {407,481},
    {491,515}, {4,140}, {146,320}, {322,332}, {339,348}, {384,417}, {419,427}, {452,515}, {4,27}, {28,125}, {4,131}, {133,149},
    {151,159}, {161,171}, {179,197}, {202,223}, {235,334}, {343,469}, {471,516}, {522,563}, {570,601}, {602,611}, {615,623}, {636,710},
    {720,746}, {4,68}, {4,12}, {18,27}, {33,43}, {81,112}, {113,122}, {147,210}, {4,110}, {113,128}, {129,301}, {302,316},
    {4,30}, {31,152}, {4,39}, {41,82}, {4,219}, {220,229}, {230,311}, {314,342}, {4,42}, {43,76}, {78,225}, {226,380},
    {11,101}, {103,209}, {4,579}, {4,83}, {4,74}, {4,31}, {32,52}, {54,77}, {78,105}, {106,186}, {4,25}, {4,74},
    {75,132}, {134,449},
};
static const pm_prog_row PM_PROGS[] = {
    { { 0x434D4202u, 0x42D44082u, 0x4345A902u, 0x43866582u }, 0x05140u,  1,   0 },   /* 200 0308a0f1346d: 19584 of 20800 bytes left out */
    { { 0x43E9F402u, 0x43706C82u, 0x42858502u, 0x43602382u }, 0x06BB0u,  1,   1 },   /* 201 153e826b5ad3: 25600 of 27568 bytes left out */
    { { 0x42D65C02u, 0x42B6BA82u, 0x42ED2302u, 0x433ECD82u }, 0x0D2C0u,  4,   2 },   /* 202 2e6aac472eee: 49024 of 53952 bytes left out */
    { { 0x4348FA02u, 0x42DF3882u, 0x43E08502u, 0x423D5982u }, 0x12E00u,  7,   6 },   /* 203 42f77b31ebf2: 55424 of 77312 bytes left out */
    { { 0x43916402u, 0x431D9882u, 0x42C6A502u, 0x42D7FF82u }, 0x17B70u,  7,  13 },   /* 204 44377568bd76: 55424 of 97136 bytes left out */
    { { 0x434EC202u, 0x43DE2282u, 0x4287D502u, 0x4296A582u }, 0x04260u,  2,  20 },   /* 205 50f371dc382d: 15360 of 16992 bytes left out */
    { { 0x43CBE202u, 0x43120E82u, 0x423D0502u, 0x4337BD82u }, 0x1AD70u, 15,  22 },   /* 206 542edebc6499: 84352 of 109936 bytes left out */
    { { 0x424C4E02u, 0x42EA9A82u, 0x43ED8102u, 0x42A66B82u }, 0x024D0u,  1,  37 },   /* 207 54e4b59fdaf0: 8192 of 9424 bytes left out */
    { { 0x42B1B802u, 0x43084E82u, 0x42345702u, 0x43E4B982u }, 0x07F20u,  6,  38 },   /* 208 68fb7b34a4d0: 16640 of 32544 bytes left out */
    { { 0x4231DA02u, 0x42A54C82u, 0x435D4502u, 0x432E6982u }, 0x0AA60u,  4,  44 },   /* 209 6cbbde2f1bfc: 39296 of 43616 bytes left out */
    { { 0x42B68C02u, 0x42BAA082u, 0x431C3F02u, 0x438F7782u }, 0x05180u,  2,  48 },   /* 210 885c18ea5ccd: 18816 of 20864 bytes left out */
    { { 0x43ABBC02u, 0x421DE282u, 0x429FB302u, 0x4224D782u }, 0x02E40u,  2,  50 },   /* 211 8be4e1baa334: 9728 of 11840 bytes left out */
    { { 0x4371F402u, 0x42CE0682u, 0x43EFCB02u, 0x4395E982u }, 0x0DA40u,  4,  52 },   /* 212 be8baeee50c2: 42624 of 55872 bytes left out */
    { { 0x43D69802u, 0x43773C82u, 0x436FE502u, 0x42A0DF82u }, 0x0C240u,  4,  56 },   /* 213 c4539324c102: 47616 of 49728 bytes left out */
    { { 0x433DD202u, 0x43EC7682u, 0x431A2D02u, 0x437CDF82u }, 0x06E50u,  2,  60 },   /* 214 c83dc5b0b7ee: 25088 of 28240 bytes left out */
    { { 0x4353EE02u, 0x43E23A82u, 0x4284AF02u, 0x436A1982u }, 0x19A30u,  1,  62 },   /* 215 cbe85abb417c: 73600 of 105008 bytes left out */
    { { 0x43715202u, 0x42FBF082u, 0x43CC1102u, 0x42C93782u }, 0x02BE0u,  1,  63 },   /* 216 cdea34a3d08b: 10112 of 11232 bytes left out */
    { { 0x4359B402u, 0x42B7D682u, 0x4390A702u, 0x438A1F82u }, 0x02AE0u,  1,  64 },   /* 217 d3e362549616: 8960 of 10976 bytes left out */
    { { 0x42AD3202u, 0x43B2F882u, 0x437A9102u, 0x42C2DB82u }, 0x06340u,  5,  65 },   /* 218 d46637430ef9: 22656 of 25408 bytes left out */
    { { 0x43505802u, 0x42EBC482u, 0x42797D02u, 0x43AA1D82u }, 0x00EC0u,  1,  70 },   /* 219 dd9ad41fb76a: 2688 of 3776 bytes left out */
    { { 0x428D1002u, 0x42803882u, 0x4306C502u, 0x43E34D82u }, 0x0E6B0u,  3,  71 },   /* 220 e8de8458194f: 56576 of 59056 bytes left out */
};
