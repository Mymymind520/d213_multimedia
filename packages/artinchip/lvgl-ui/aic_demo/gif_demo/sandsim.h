#ifndef SANDSIM_H
#define SANDSIM_H

#ifdef __cplusplus
extern "C" {
#endif

// ==================== 配置 ====================
#define SIM_WIDTH       320
#define SIM_HEIGHT      240
#define TOTAL_CELLS     (SIM_WIDTH * SIM_HEIGHT)

// ==================== 物质类型ID定义 ====================
// 注意：每个ID对应一种独特的物质，具有不同的物理和化学特性

#define MAT_ID_EMPTY    0   // 空/空白 - 表示没有物质的空间，粒子可以移动进来
#define MAT_ID_SAND     1   // 沙 - 固体，下沉，会堆积形成斜坡，不可燃
#define MAT_ID_WATER    2   // 水 - 液体，会流动，下沉，可以灭火，遇岩浆产生蒸汽
#define MAT_ID_SALT     3   // 盐 - 固体，类似沙子，但可溶于水（本版本未实现溶解）
#define MAT_ID_WOOD     4   // 木头 - 固体，不移动，可燃，被火点燃后变成火焰
#define MAT_ID_FIRE     5   // 火 - 气体，上升，会蔓延，点燃可燃物，遇水熄灭，产生烟雾
#define MAT_ID_SMOKE    6   // 烟 - 气体，上升扩散，火焰熄灭时产生，会慢慢消散
#define MAT_ID_EMBER    7   // 余烬 - 固体，类似沙子，慢慢熄灭变成烟雾，燃烧后的残留物
#define MAT_ID_STEAM    8   // 蒸汽 - 气体，上升，遇冷凝结成水，岩浆遇水产生
#define MAT_ID_GUNPOWDER 9  // 火药 - 固体，下沉，遇火/岩浆会爆炸，产生火焰和冲击
#define MAT_ID_OIL      10  // 油 - 液体，浮在水上（密度小于水），可燃，遇火会燃烧
#define MAT_ID_LAVA     11  // 岩浆 - 液体，下沉，会熔化大部分固体，遇水产生蒸汽和石头，冷却后变石头
#define MAT_ID_STONE    12  // 石头 - 固体，不移动，不可燃，不会被岩浆熔化（最坚固的物质）
#define MAT_ID_ACID     13  // 酸 - 液体，下沉，会腐蚀木头、火药等可燃物，遇石头无效

#define MATERIAL_COUNT 14  // 物质总数（0-13，共14种）

// 物质属性标志
#define PROP_SOLID      0x01
#define PROP_LIQUID     0x02
#define PROP_GAS        0x04
#define PROP_FLAMMABLE  0x08
#define PROP_DENSE      0x10  // 密度大于水
#define PROP_LIGHT      0x20  // 密度小于水

// ==================== 接口 ====================
void sim_init(void);
void sim_update(void);
uint8_t sim_get_particle(int x, int y);
void sim_set_particle(int x, int y, uint8_t type);
void sim_add_particle(int x, int y, uint8_t type, int radius);
void sim_clear(void);
void sim_set_brush(uint8_t type);
uint8_t sim_get_brush(void);
void sim_set_paused(bool paused);
bool sim_is_paused(void);

// 获取物质属性
uint8_t sim_get_material_properties(uint8_t type);
const char* sim_get_material_name(uint8_t type);


#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif
