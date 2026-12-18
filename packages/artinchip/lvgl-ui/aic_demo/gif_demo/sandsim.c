#include <unistd.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lvgl.h"

#include "sandsim.h"

// ==================== 数据结构 ====================
static uint8_t grid[SIM_WIDTH][SIM_HEIGHT];
static uint8_t next_grid[SIM_WIDTH][SIM_HEIGHT];
static uint8_t current_brush = MAT_ID_SAND;
static bool paused = false;

// 物质属性表
static const uint8_t material_props[] = {
    [MAT_ID_EMPTY]      = 0x00,
    [MAT_ID_SAND]       = PROP_SOLID | PROP_DENSE,
    [MAT_ID_WATER]      = PROP_LIQUID,
    [MAT_ID_SALT]       = PROP_SOLID | PROP_DENSE,
    [MAT_ID_WOOD]       = PROP_SOLID | PROP_FLAMMABLE | PROP_LIGHT,
    [MAT_ID_FIRE]       = PROP_GAS,
    [MAT_ID_SMOKE]      = PROP_GAS | PROP_LIGHT,
    [MAT_ID_EMBER]      = PROP_SOLID | PROP_DENSE,
    [MAT_ID_STEAM]      = PROP_GAS | PROP_LIGHT,
    [MAT_ID_GUNPOWDER]  = PROP_SOLID | PROP_FLAMMABLE | PROP_DENSE,
    [MAT_ID_OIL]        = PROP_LIQUID | PROP_FLAMMABLE,
    [MAT_ID_LAVA]       = PROP_LIQUID | PROP_DENSE,
    [MAT_ID_STONE]      = PROP_SOLID | PROP_DENSE,
    [MAT_ID_ACID]       = PROP_LIQUID
};

static const char* material_names[] = {
    [MAT_ID_EMPTY]      = "Empty",
    [MAT_ID_SAND]       = "Sand",
    [MAT_ID_WATER]      = "Water",
    [MAT_ID_SALT]       = "Salt",
    [MAT_ID_WOOD]       = "Wood",
    [MAT_ID_FIRE]       = "Fire",
    [MAT_ID_SMOKE]      = "Smoke",
    [MAT_ID_EMBER]      = "Ember",
    [MAT_ID_STEAM]      = "Steam",
    [MAT_ID_GUNPOWDER]  = "Gunpowder",
    [MAT_ID_OIL]        = "Oil",
    [MAT_ID_LAVA]       = "Lava",
    [MAT_ID_STONE]      = "Stone",
    [MAT_ID_ACID]       = "Acid"
};

// ==================== 辅助函数 ====================
static inline int rand_range(int min, int max) {
    return min + rand() % (max - min + 1);
}

static inline bool is_solid(uint8_t type) {
    return material_props[type] & PROP_SOLID;
}

static inline bool is_liquid(uint8_t type) {
    return material_props[type] & PROP_LIQUID;
}

static inline bool is_gas(uint8_t type) {
    return material_props[type] & PROP_GAS;
}

static inline bool is_flammable(uint8_t type) {
    return material_props[type] & PROP_FLAMMABLE;
}

static inline bool is_dense(uint8_t type) {
    return material_props[type] & PROP_DENSE;
}

// 交换两个格子
static inline void swap_with_next(int x, int y, int nx, int ny, uint8_t type) {
    next_grid[nx][ny] = type;
}

// ==================== 物质更新函数 ====================

// 固体物质（沙、盐、火药、余烬）
static void update_solid(int x, int y, uint8_t type) {
    // 如果在最后一行（底部），直接停留
    if (y + 1 >= SIM_HEIGHT) {
        next_grid[x][y] = type;
        return;
    }
    
    // 正下方
    if (grid[x][y+1] == MAT_ID_EMPTY) {
        next_grid[x][y+1] = type;
        return;
    }
    
    // 检查下方是否为液体（固体可以沉入液体）
    if (is_liquid(grid[x][y+1]) && type != MAT_ID_GUNPOWDER) {
        // 固体下沉替换液体
        next_grid[x][y+1] = type;
        next_grid[x][y] = grid[x][y+1];  // 液体上浮
        return;
    }
    
    // 斜下方移动（随机左右）
    int dir = (rand() & 1) ? 1 : -1;
    int new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y+1] == MAT_ID_EMPTY) {
        next_grid[new_x][y+1] = type;
        return;
    }
    
    new_x = x - dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y+1] == MAT_ID_EMPTY) {
        next_grid[new_x][y+1] = type;
        return;
    }
    
    next_grid[x][y] = type;
}

// 液体物质（水、油、岩浆、酸）
static void update_liquid(int x, int y, uint8_t type) {
    // 如果在最后一行（底部），直接停留
    if (y + 1 >= SIM_HEIGHT) {
        next_grid[x][y] = type;
        return;
    }
    
    // 优先正下方
    if (grid[x][y+1] == MAT_ID_EMPTY) {
        next_grid[x][y+1] = type;
        return;
    }
    
    // 检查下方是否是可替换的固体（岩浆熔化、酸腐蚀）
    if (type == MAT_ID_LAVA && is_solid(grid[x][y+1]) && grid[x][y+1] != MAT_ID_STONE) {
        // 岩浆熔化大部分固体
        next_grid[x][y+1] = MAT_ID_LAVA;
        next_grid[x][y] = MAT_ID_EMPTY;
        return;
    }
    
    if (type == MAT_ID_ACID && is_solid(grid[x][y+1]) && grid[x][y+1] != MAT_ID_STONE) {
        // 酸腐蚀固体
        next_grid[x][y+1] = MAT_ID_ACID;
        next_grid[x][y] = MAT_ID_EMPTY;
        return;
    }
    
    // 斜下方
    int dir = (rand() & 1) ? 1 : -1;
    int new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y+1] == MAT_ID_EMPTY) {
        next_grid[new_x][y+1] = type;
        return;
    }
    
    new_x = x - dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y+1] == MAT_ID_EMPTY) {
        next_grid[new_x][y+1] = type;
        return;
    }
    
    // 水平流动（液体特性）
    dir = (rand() & 1) ? 1 : -1;
    new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y] == MAT_ID_EMPTY) {
        next_grid[new_x][y] = type;
        return;
    }
    
    new_x = x - dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y] == MAT_ID_EMPTY) {
        next_grid[new_x][y] = type;
        return;
    }
    
    next_grid[x][y] = type;
}

// 气体物质（烟、蒸汽、火）- 向上移动，顶部边界处理
static void update_gas(int x, int y, uint8_t type) {
    // 如果在第一行（顶部），停留
    if (y - 1 < 0) {
        next_grid[x][y] = type;
        return;
    }
    
    // 优先正上方
    if (grid[x][y-1] == MAT_ID_EMPTY) {
        next_grid[x][y-1] = type;
        return;
    }
    
    // 斜上方
    int dir = (rand() & 1) ? 1 : -1;
    int new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y-1] == MAT_ID_EMPTY) {
        next_grid[new_x][y-1] = type;
        return;
    }
    
    new_x = x - dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y-1] == MAT_ID_EMPTY) {
        next_grid[new_x][y-1] = type;
        return;
    }
    
    // 水平扩散
    dir = (rand() & 1) ? 1 : -1;
    new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH && grid[new_x][y] == MAT_ID_EMPTY) {
        next_grid[new_x][y] = type;
        return;
    }
    
    next_grid[x][y] = type;
}

// 特殊物质更新
static void update_fire(int x, int y) {
    // 熄灭概率
    if (rand_range(0, 99) < 1) {
        next_grid[x][y] = MAT_ID_SMOKE;
        return;
    }
    
    // 顶部边界检查
    if (y - 1 >= 0) {
        if (grid[x][y-1] == MAT_ID_EMPTY) {
            next_grid[x][y-1] = MAT_ID_FIRE;
            return;
        }
        
        // 引燃可燃物
        if (is_flammable(grid[x][y-1])) {
            next_grid[x][y-1] = MAT_ID_FIRE;
            return;
        }
    } else {
        // 在顶部边界，无法上升
        next_grid[x][y] = MAT_ID_FIRE;
        return;
    }
    
    // 随机方向蔓延
    int dir = (rand() & 1) ? 1 : -1;
    int new_x = x + dir;
    if (new_x >= 0 && new_x < SIM_WIDTH) {
        if (y - 1 >= 0 && grid[new_x][y-1] == MAT_ID_EMPTY) {
            next_grid[new_x][y-1] = MAT_ID_FIRE;
            return;
        }
        if (is_flammable(grid[new_x][y])) {
            next_grid[new_x][y] = MAT_ID_FIRE;
            return;
        }
    }
    
    next_grid[x][y] = MAT_ID_FIRE;
}

static void update_ember(int x, int y) {
    // 余烬慢慢熄灭变成烟
    if (rand_range(0, 99) < 5) {
        next_grid[x][y] = MAT_ID_SMOKE;
        return;
    }
    
    // 像固体一样下落（已包含底部边界处理）
    update_solid(x, y, MAT_ID_EMBER);
}

static void update_steam(int x, int y) {
    // 顶部边界检查
    if (y - 1 >= 0 && grid[x][y-1] == MAT_ID_EMPTY) {
        next_grid[x][y-1] = MAT_ID_STEAM;
        return;
    }
    
    // 冷凝成水（概率）
    if (rand_range(0, 99) < 2) {
        next_grid[x][y] = MAT_ID_WATER;
        return;
    }
    
    // 如果在顶部且无法上升，停留
    if (y - 1 < 0) {
        next_grid[x][y] = MAT_ID_STEAM;
        return;
    }
    
    update_gas(x, y, MAT_ID_STEAM);
}

static void update_gunpowder(int x, int y) {
    // 检查周围是否有火
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (grid[nx][ny] == MAT_ID_FIRE || grid[nx][ny] == MAT_ID_LAVA) {
                    // 爆炸！变成火和烟
                    next_grid[x][y] = MAT_ID_FIRE;
                    for (int i = -1; i <= 1; i++) {
                        for (int j = -1; j <= 1; j++) {
                            int ex = x + i, ey = y + j;
                            if (ex >= 0 && ex < SIM_WIDTH && ey >= 0 && ey < SIM_HEIGHT) {
                                if (grid[ex][ey] == MAT_ID_GUNPOWDER) {
                                    next_grid[ex][ey] = MAT_ID_FIRE;
                                }
                            }
                        }
                    }
                    return;
                }
            }
        }
    }
    
    update_solid(x, y, MAT_ID_GUNPOWDER);
}

static void update_oil(int x, int y) {
    // 底部边界检查
    if (y + 1 >= SIM_HEIGHT) {
        next_grid[x][y] = MAT_ID_OIL;
        return;
    }
    
    // 油浮在水上（密度小于水）
    if (grid[x][y+1] == MAT_ID_WATER) {
        // 油和水交换
        next_grid[x][y+1] = MAT_ID_OIL;
        next_grid[x][y] = MAT_ID_WATER;
        return;
    }
    
    // 检查是否被点燃
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (grid[nx][ny] == MAT_ID_FIRE || grid[nx][ny] == MAT_ID_LAVA) {
                    next_grid[x][y] = MAT_ID_FIRE;
                    return;
                }
            }
        }
    }
    
    update_liquid(x, y, MAT_ID_OIL);
}

static void update_lava(int x, int y) {
    // 底部边界检查
    if (y + 1 >= SIM_HEIGHT) {
        next_grid[x][y] = MAT_ID_LAVA;
        return;
    }
    
    // 冷却变成石头
    if (rand_range(0, 999) < 2) {
        next_grid[x][y] = MAT_ID_STONE;
        return;
    }
    
    // 遇水产生蒸汽和石头
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (grid[nx][ny] == MAT_ID_WATER) {
                    next_grid[nx][ny] = MAT_ID_STEAM;
                    next_grid[x][y] = MAT_ID_STONE;
                    return;
                }
            }
        }
    }
    
    update_liquid(x, y, MAT_ID_LAVA);
}

static void update_acid(int x, int y) {
    // 底部边界检查
    if (y + 1 >= SIM_HEIGHT) {
        next_grid[x][y] = MAT_ID_ACID;
        return;
    }
    
    // 酸腐蚀木头和可燃物
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (grid[nx][ny] == MAT_ID_WOOD || 
                    grid[nx][ny] == MAT_ID_GUNPOWDER ||
                    (is_flammable(grid[nx][ny]) && grid[nx][ny] != MAT_ID_STONE)) {
                    next_grid[nx][ny] = MAT_ID_EMPTY;
                    next_grid[x][y] = MAT_ID_ACID;
                    return;
                }
            }
        }
    }
    
    update_liquid(x, y, MAT_ID_ACID);
}

static void update_wood(int x, int y) {
    // 木头不移动，只检查燃烧（底部边界不影响）
    // 检查周围是否有火
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (grid[nx][ny] == MAT_ID_FIRE || grid[nx][ny] == MAT_ID_LAVA) {
                    if (rand_range(0, 99) < 20) {
                        next_grid[x][y] = MAT_ID_FIRE;
                        return;
                    }
                }
            }
        }
    }
    
    next_grid[x][y] = MAT_ID_WOOD;
}

// 检查坐标是否在网格范围内
static bool is_valid_pos(int x, int y) {
    return (x >= 0 && x < SIM_WIDTH && y >= 0 && y < SIM_HEIGHT);
}

static bool can_move_to(int x, int y, uint8_t mat_id) {
    if (!is_valid_pos(x, y)) return false;
    uint8_t target_mat = grid[x][y];
    
    if (target_mat == MAT_ID_EMPTY) return true;
    
    uint8_t src_props = sim_get_material_properties(mat_id);
    uint8_t target_props = sim_get_material_properties(target_mat);
    
    // 固体沉入液体
    if ((src_props & PROP_DENSE) && (target_props & PROP_LIQUID)) {
        return true; 
    }
    // 液体穿过气体
    if ((src_props & PROP_LIQUID) && (target_props & PROP_GAS)) {
        return true; 
    }
    
    // ================= 新增：液体间的密度置换 =================
    // 水比油重，可以进入油的格子（发生交换后油就浮上去了）
    if (mat_id == MAT_ID_WATER && target_mat == MAT_ID_OIL) {
        return true;
    }
    // 酸比水和油都重，可以沉到底部
    if (mat_id == MAT_ID_ACID && (target_mat == MAT_ID_WATER || target_mat == MAT_ID_OIL)) {
        return true;
    }
    // ==========================================================

    return false;
}

// 交换两个格子的物质（用于实现掉落和挤占）
static void swap_cells(int x1, int y1, int x2, int y2) {
    uint8_t temp = grid[x1][y1];
    grid[x1][y1] = grid[x2][y2];
    grid[x2][y2] = temp;
}

// 核心更新循环，需要在主循环或定时器中不断调用
void sim_update(void) {
    if (sim_is_paused()) return;

    // 单缓冲自下而上更新（Falling Sand的标准做法）
    // 为了防止沙子总是向同一个方向倾斜，我们可以加入一点随机性决定是先看左边还是先看右边
    int dir = (rand() % 2 == 0) ? 1 : -1;

    for (int y = SIM_HEIGHT - 1; y >= 0; y--) {
        for (int i = 0; i < SIM_WIDTH; i++) {
            // 根据方向交替遍历X，避免物质流动偏向一侧
            int x = (dir == 1) ? i : (SIM_WIDTH - 1 - i);
            uint8_t mat = grid[x][y];

            if (mat == MAT_ID_EMPTY) continue;
            // ================= 新增：化学反应/溶解逻辑 =================
            if (mat == MAT_ID_SALT || mat == MAT_ID_ACID) {
                // 检查上下左右相邻的格子是否有水
                bool touches_water = false;
                if (is_valid_pos(x, y - 1) && grid[x][y - 1] == MAT_ID_WATER) touches_water = true;
                else if (is_valid_pos(x, y + 1) && grid[x][y + 1] == MAT_ID_WATER) touches_water = true;
                else if (is_valid_pos(x - 1, y) && grid[x - 1][y] == MAT_ID_WATER) touches_water = true;
                else if (is_valid_pos(x + 1, y) && grid[x + 1][y] == MAT_ID_WATER) touches_water = true;

                if (touches_water) {
                    // 加入 10% 的概率判定，这样溶解会有一个像“被渐渐吃掉”的视觉过渡，而不是瞬间消失
                    if (rand() % 100 < 10) {
                        // 溶解后可以选择变成空白，或者被水稀释变成水。这里演示变成空白。
                        grid[x][y] = MAT_ID_EMPTY; 
                        continue; // 这个粒子已经溶解没了，直接跳过后面的重力移动逻辑
                    }
                }
            }
            // --- 固体掉落逻辑 (沙子, 盐, 火药) ---
            if (mat == MAT_ID_SAND || mat == MAT_ID_SALT || mat == MAT_ID_GUNPOWDER || mat == MAT_ID_EMBER) {
                if (can_move_to(x, y + 1, mat)) { // 正下方
                    swap_cells(x, y, x, y + 1);
                } else if (can_move_to(x - dir, y + 1, mat)) { // 随机斜下方1
                    swap_cells(x, y, x - dir, y + 1);
                } else if (can_move_to(x + dir, y + 1, mat)) { // 随机斜下方2
                    swap_cells(x, y, x + dir, y + 1);
                }
            }
            // --- 液体流动逻辑 (水, 油, 酸, 岩浆) ---
            else if (mat == MAT_ID_WATER || mat == MAT_ID_OIL || mat == MAT_ID_LAVA || mat == MAT_ID_ACID) {
                if (can_move_to(x, y + 1, mat)) { // 先尝试向下
                    swap_cells(x, y, x, y + 1);
                } else if (can_move_to(x - dir, y + 1, mat)) { // 尝试斜下
                    swap_cells(x, y, x - dir, y + 1);
                } else if (can_move_to(x + dir, y + 1, mat)) { // 尝试斜下
                    swap_cells(x, y, x + dir, y + 1);
                } else if (can_move_to(x - dir, y, mat)) { // 尝试水平流动
                    swap_cells(x, y, x - dir, y);
                } else if (can_move_to(x + dir, y, mat)) { // 尝试水平流动
                    swap_cells(x, y, x + dir, y);
                }
            }
            // --- 气体上升逻辑 (火, 烟雾, 蒸汽) ---
            else if (mat == MAT_ID_FIRE || mat == MAT_ID_SMOKE || mat == MAT_ID_STEAM) {
                // 气体寿命/熄灭逻辑 (随机消失)
                if (rand() % 100 < 5) { // 5% 概率消散
                    grid[x][y] = MAT_ID_EMPTY;
                    continue;
                }
                
                if (can_move_to(x, y - 1, mat)) { // 尝试向上
                    swap_cells(x, y, x, y - 1);
                } else if (can_move_to(x - dir, y - 1, mat)) { // 尝试斜上
                    swap_cells(x, y, x - dir, y - 1);
                } else if (can_move_to(x + dir, y - 1, mat)) { // 尝试斜上
                    swap_cells(x, y, x + dir, y - 1);
                } else if (can_move_to(x - dir, y, mat)) { // 尝试水平扩散
                    swap_cells(x, y, x - dir, y);
                }
            }
            // --- 不移动的固体 (木头, 石头) ---
            // 直接保持原样即可
        }
    }
}

// ==================== 接口实现 ====================
void sim_init(void) {
    memset(grid, MAT_ID_EMPTY, sizeof(grid));
    memset(next_grid, MAT_ID_EMPTY, sizeof(next_grid));
    current_brush = MAT_ID_SAND;
    paused = false;
    srand(12345);
}

uint8_t sim_get_particle(int x, int y) {
    if (x < 0 || x >= SIM_WIDTH || y < 0 || y >= SIM_HEIGHT)
        return MAT_ID_EMPTY;
    return grid[x][y];
}

void sim_set_particle(int x, int y, uint8_t type) {
    if (x >= 0 && x < SIM_WIDTH && y >= 0 && y < SIM_HEIGHT) {
        if (type < MATERIAL_COUNT) {
            grid[x][y] = type;
        }
    }
}

void sim_add_particle(int x, int y, uint8_t type, int radius) {
    if (type == MAT_ID_EMPTY || type >= MATERIAL_COUNT) return;
    
    int r_sq = radius * radius;
    for (int dx = -radius; dx <= radius; dx++) {
        for (int dy = -radius; dy <= radius; dy++) {
            int nx = x + dx, ny = y + dy;
            if (nx >= 0 && nx < SIM_WIDTH && ny >= 0 && ny < SIM_HEIGHT) {
                if (dx*dx + dy*dy <= r_sq) {
                    if (grid[nx][ny] == MAT_ID_EMPTY || type == MAT_ID_FIRE || type == MAT_ID_LAVA) {
                        grid[nx][ny] = type;
                    }
                }
            }
        }
    }
}

// 外部调用接口：放置物质
void sim_place_material(int x, int y, uint8_t mat_id, int radius) {
    for (int dy = -radius; dy <= radius; dy++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (dx*dx + dy*dy <= radius*radius) {
                if (is_valid_pos(x + dx, y + dy)) {
                    grid[x + dx][y + dy] = mat_id;
                }
            }
        }
    }
}

void sim_clear(void) {
    memset(grid, MAT_ID_EMPTY, sizeof(grid));
}

void sim_set_brush(uint8_t type) {
    if (type < MATERIAL_COUNT && type != MAT_ID_EMPTY) {
        current_brush = type;
    }
}

uint8_t sim_get_brush(void) {
    return current_brush;
}

void sim_set_paused(bool paused_state) {
    paused = paused_state;
}

bool sim_is_paused(void) {
    return paused;
}

uint8_t sim_get_material_properties(uint8_t type) {
    if (type < MATERIAL_COUNT) return material_props[type];
    return 0;
}

const char* sim_get_material_name(uint8_t type) {
    if (type < MATERIAL_COUNT) return material_names[type];
    return "Unknown";
}


// RGB565颜色表
static const uint16_t material_colors[] = {
    [MAT_ID_EMPTY]      = 0x0000,  // 黑色
    [MAT_ID_SAND]       = 0xFD20,  // 沙黄色
    [MAT_ID_WATER]      = 0x041F,  // 蓝色
    [MAT_ID_SALT]       = 0xFFFF,  // 白色
    [MAT_ID_WOOD]       = 0x8400,  // 棕色
    [MAT_ID_FIRE]       = 0xF800,  // 红色
    [MAT_ID_SMOKE]      = 0x8410,  // 灰色
    [MAT_ID_EMBER]      = 0xFC00,  // 橙红色
    [MAT_ID_STEAM]      = 0xAD55,  // 浅灰蓝
    [MAT_ID_GUNPOWDER]  = 0x4208,  // 深灰色
    [MAT_ID_OIL]        = 0x3D0E,  // 深棕色
    [MAT_ID_LAVA]       = 0xFE00,  // 亮橙色
    [MAT_ID_STONE]      = 0x7BEF,  // 浅灰色
    [MAT_ID_ACID]       = 0x07E0,  // 亮绿色
};

void render_particle(int x, int y) {
    uint8_t type = sim_get_particle(x, y);
    //lcd_draw_pixel(x, y, material_colors[type]);
}

void render_full(void) {
    for (int y = 0; y < SIM_HEIGHT; y++) {
        for (int x = 0; x < SIM_WIDTH; x++) {
            render_particle(x, y);
        }
    }
}
