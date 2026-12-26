#ifndef _ADS1115_H_
#define _ADS1115_H_

#include "zf_common_headfile.h"

#ifdef __cplusplus
extern "C" {
#endif

// ============ ADS1115 寄存器地址 ============
#define ADS1115_REG_CONVERSION   (0x00)
#define ADS1115_REG_CONFIG       (0x01)

// ============ 7-bit I2C 地址（ADDR 引脚决定）===========
// ADDR=GND -> 0x48
// ADDR=VDD -> 0x49
// ADDR=SDA -> 0x4A
// ADDR=SCL -> 0x4B
typedef enum
{
    ADS1115_ADDR_GND = 0x48,
    ADS1115_ADDR_VDD = 0x49,
    ADS1115_ADDR_SDA = 0x4A,
    ADS1115_ADDR_SCL = 0x4B,
} ads1115_addr_t;

// ============ MUX (输入选择) ============
// 单端测量：AINx 相对 GND
typedef enum
{
    ADS1115_MUX_AIN0_GND = 0x4,
    ADS1115_MUX_AIN1_GND = 0x5,
    ADS1115_MUX_AIN2_GND = 0x6,
    ADS1115_MUX_AIN3_GND = 0x7,
} ads1115_mux_t;

// ============ PGA (量程/增益) ============
// 对应满量程 FS（Full-Scale），用于把 raw 换算成电压
typedef enum
{
    ADS1115_PGA_6_144V = 0x0,   // FS = ±6.144V
    ADS1115_PGA_4_096V = 0x1,   // FS = ±4.096V
    ADS1115_PGA_2_048V = 0x2,   // FS = ±2.048V (默认常用)
    ADS1115_PGA_1_024V = 0x3,   // FS = ±1.024V
    ADS1115_PGA_0_512V = 0x4,   // FS = ±0.512V
    ADS1115_PGA_0_256V = 0x5,   // FS = ±0.256V
} ads1115_pga_t;

// ============ DR (采样率) ============
typedef enum
{
    ADS1115_DR_8SPS   = 0x0,
    ADS1115_DR_16SPS  = 0x1,
    ADS1115_DR_32SPS  = 0x2,
    ADS1115_DR_64SPS  = 0x3,
    ADS1115_DR_128SPS = 0x4,    // 常用
    ADS1115_DR_250SPS = 0x5,
    ADS1115_DR_475SPS = 0x6,
    ADS1115_DR_860SPS = 0x7,
} ads1115_dr_t;

// ============ 工作模式 ============
typedef enum
{
    ADS1115_MODE_CONTINUOUS = 0, // 连续转换
    ADS1115_MODE_SINGLESHOT = 1, // 单次转换
} ads1115_mode_t;

// 设备对象：把 soft_iic_info_struct “包一层”
typedef struct
{
    soft_iic_info_struct *iic;
    ads1115_pga_t         pga;
    ads1115_dr_t          dr;
} ads1115_t;

// 初始化：绑定 IIC 对象 + 设置 7bit 地址
void    ads1115_init(ads1115_t *dev, soft_iic_info_struct *iic, uint8 addr_7bit);

// 配置（不触发转换）：设置通道/量程/速率/模式
void    ads1115_config(ads1115_t *dev, ads1115_mux_t mux, ads1115_pga_t pga, ads1115_dr_t dr, ads1115_mode_t mode);

// 单次模式：触发一次转换（OS=1）
void    ads1115_start_single(ads1115_t *dev, ads1115_mux_t mux);

// 判断转换是否完成：读取配置寄存器 OS 位（1=完成）
uint8   ads1115_is_ready(ads1115_t *dev);

// 读原始值：读 conversion 寄存器（16-bit 有符号）
int16   ads1115_read_raw(ads1115_t *dev);

// 单次读取（阻塞轮询）：触发 -> 等待 -> 读 raw
// max_poll：最大轮询次数（防止卡死），例如 5000
// 返回 1 成功，0 超时失败
uint8   ads1115_read_single_raw_blocking(ads1115_t *dev, ads1115_mux_t mux, int16 *out_raw, uint32 max_poll);

// raw 换算成 mV（毫伏），只做线性换算，不做校准
int32   ads1115_raw_to_mv(int16 raw, ads1115_pga_t pga);


#ifdef __cplusplus
}
#endif

#endif // _ADS1115_H_
