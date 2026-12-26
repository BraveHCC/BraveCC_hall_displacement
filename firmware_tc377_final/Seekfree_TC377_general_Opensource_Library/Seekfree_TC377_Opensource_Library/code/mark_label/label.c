#include "label.h"



//打表
extern const int32_t raw_table[RAW_TABLE_SIZE] = {
    21306, 21311, 21317, 21324, 21332, 21341, 21349, 21359, 21369, 21379,
    21389, 21401, 21413, 21424, 21439, 21451, 21466, 21482, 21500, 21516,
    21533, 21556, 21577, 21600, 21626, 21650, 21679, 21709, 21740, 21776,
    21810, 21849, 21894, 21936, 21983, 22037, 22085, 22151, 22215, 22285,
    22358, 22431, 22517, 22609, 22711, 22843, 22952, 23096, 23232, 23385,
    23562, 23762, 23952, 24202, 24453, 24732, 25028, 25334, 25693, 26092,
    26583, 27066, 27557, 28137, 28709, 29399, 30196, 30918, 31761, 32633,
};


int32_t iir_filter_i32(int32_t in)
{
    // y = 7/8*y + 1/8*in  （平滑但不迟钝）
    static int32_t y = 0;
    if (y == 0) y = in;  // 上电初始化
    y = (y * 7 + in) / 8;
    return y;
}


// 返回：位移，单位 0.01cm（例如 123 表示 1.23cm）
int32_t raw_to_pos_0p01cm(int32_t raw)
{
    const int32_t r0 = raw_table[0];
    const int32_t rN = raw_table[RAW_TABLE_SIZE - 1];
    const int inc = (rN > r0);   // 1=递增表，0=递减表

    // 边界钳位
    if ((inc && raw <= r0) || (!inc && raw >= r0)) return 0;
    if ((inc && raw >= rN) || (!inc && raw <= rN)) return POS_MAX_0P01CM;

    // 二分查找区间：找到 lo，使 raw_table[lo] <= raw < raw_table[lo+1]（递增情况）
    int lo = 0, hi = RAW_TABLE_SIZE - 1;
    while (hi - lo > 1)
    {
        int mid = (lo + hi) >> 1;
        int32_t rm = raw_table[mid];

        if (inc)
        {
            if (raw >= rm) lo = mid;
            else hi = mid;
        }
        else
        {
            if (raw <= rm) lo = mid;
            else hi = mid;
        }
    }

    int32_t a = raw_table[lo];
    int32_t b = raw_table[lo + 1];

    // 线性插值：在 0.1cm 这段里算出 0..10 的小数份（单位 0.01cm）
    // frac10 = (raw - a) * 10 / (b - a)
    int32_t den = (b - a);
    if (den == 0) return lo * POS_STEP_0P01CM; // 极端保护

    int32_t num = (raw - a) * POS_STEP_0P01CM; // *10
    int32_t frac = num / den;                  // 0..10（递增时）
    if (!inc) frac = -frac;                    // 递减表，方向反一下

    int32_t pos = lo * POS_STEP_0P01CM + frac;

    // 再钳位一次，避免边界除法带来的 +-1 抖动越界
    if (pos < 0) pos = 0;
    if (pos > POS_MAX_0P01CM) pos = POS_MAX_0P01CM;

    return pos;
}
