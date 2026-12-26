#include "ADS1115.h"

// 组装配置寄存器（16bit）
// 位定义（ADS1115 标准）：
// [15] OS
// [14:12] MUX
// [11:9] PGA
// [8] MODE
// [7:5] DR
// [4] COMP_MODE
// [3] COMP_POL
// [2] COMP_LAT
// [1:0] COMP_QUE
static uint16 ads1115_build_config(ads1115_mux_t mux, ads1115_pga_t pga, ads1115_dr_t dr, ads1115_mode_t mode, uint8 os_start)
{
    uint16 cfg = 0;

    // OS
    if(os_start) cfg |= (1u << 15);

    // MUX / PGA / MODE / DR
    cfg |= ((uint16)mux  & 0x07u) << 12;
    cfg |= ((uint16)pga  & 0x07u) << 9;
    cfg |= ((uint16)mode & 0x01u) << 8;
    cfg |= ((uint16)dr   & 0x07u) << 5;

    // 比较器功能禁用：COMP_QUE=11
    cfg |= 0x0003u;

    return cfg;
}

// 写 16bit 到 Config 寄存器（大端：MSB 在前）
static void ads1115_write_config_u16(ads1115_t *dev, uint16 cfg)
{
    uint8 buf[2];
    buf[0] = (uint8)(cfg >> 8);
    buf[1] = (uint8)(cfg & 0xFF);

    soft_iic_write_8bit_registers(dev->iic, ADS1115_REG_CONFIG, buf, 2);
}

static uint16 ads1115_read_config_u16(ads1115_t *dev)
{
    uint8 buf[2];
    soft_iic_read_8bit_registers(dev->iic, ADS1115_REG_CONFIG, buf, 2);
    return (uint16)((buf[0] << 8) | buf[1]);
}

void ads1115_init(ads1115_t *dev, soft_iic_info_struct *iic, uint8 addr_7bit)
{
    dev->iic = iic;

    // 关键：soft_iic_info_struct->addr 是 7-bit 地址
    dev->iic->addr = addr_7bit;

    // 给个默认值（用户不配也能跑）
    dev->pga = ADS1115_PGA_4_096V;
    dev->dr  = ADS1115_DR_128SPS;
}

void ads1115_config(ads1115_t *dev, ads1115_mux_t mux, ads1115_pga_t pga, ads1115_dr_t dr, ads1115_mode_t mode)
{
    dev->pga = pga;
    dev->dr  = dr;

    // os_start=0：不触发转换（尤其连续模式没必要每次 OS=1）
    uint16 cfg = ads1115_build_config(mux, pga, dr, mode, 0);
    ads1115_write_config_u16(dev, cfg);
}

void ads1115_start_single(ads1115_t *dev, ads1115_mux_t mux)
{
    // 单次模式下 OS=1 触发一次转换
    uint16 cfg = ads1115_build_config(mux, dev->pga, dev->dr, ADS1115_MODE_SINGLESHOT, 1);
    ads1115_write_config_u16(dev, cfg);
}

uint8 ads1115_is_ready(ads1115_t *dev)
{
    // OS=1 表示完成（单次模式下会从 0 -> 1）
    return (uint8)((ads1115_read_config_u16(dev) >> 15) & 0x01u);
}

int16 ads1115_read_raw(ads1115_t *dev)
{
    uint8 buf[2];
    soft_iic_read_8bit_registers(dev->iic, ADS1115_REG_CONVERSION, buf, 2);
    return (int16)((buf[0] << 8) | buf[1]);
}

uint8 ads1115_read_single_raw_blocking(ads1115_t *dev, ads1115_mux_t mux, int16 *out_raw, uint32 max_poll)
{
    uint32 i;

    ads1115_start_single(dev, mux);

    for(i = 0; i < max_poll; i++)
    {
        if(ads1115_is_ready(dev))
        {
            *out_raw = ads1115_read_raw(dev);
            return 1;
        }
    }
    return 0; // 超时
}

int32 ads1115_raw_to_mv(int16 raw, ads1115_pga_t pga)
{
    // LSB = FS / 32768（因为 raw 是 int16，范围 -32768~32767）
    // 用 mV 计算，避免浮点：
    // mv = raw * FS_mV / 32768

    int32 fs_mv;

    switch(pga)
    {
        case ADS1115_PGA_6_144V: fs_mv = 6144; break;
        case ADS1115_PGA_4_096V: fs_mv = 4096; break;
        case ADS1115_PGA_2_048V: fs_mv = 2048; break;
        case ADS1115_PGA_1_024V: fs_mv = 1024; break;
        case ADS1115_PGA_0_512V: fs_mv = 512;  break;
        default:                fs_mv = 256;  break; // ADS1115_PGA_0_256V
    }

    // 注意：raw 可能为负（如果你用差分测量会出现），单端一般非负
    return (int32)raw * fs_mv / 32768;
}


