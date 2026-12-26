/*********************************************************************************************************************
* TC377 Opensourec Library 即（TC377 开源库）是一个基于官方 SDK 接口的第三方开源库
* Copyright (c) 2022 SEEKFREE 逐飞科技
*
* 本文件是 TC377 开源库的一部分
*
* TC377 开源库 是免费软件
* 您可以根据自由软件基金会发布的 GPL（GNU General Public License，即 GNU通用公共许可证）的条款
* 即 GPL 的第3版（即 GPL3.0）或（您选择的）任何后来的版本，重新发布和/或修改它
*
* 本开源库的发布是希望它能发挥作用，但并未对其作任何的保证
* 甚至没有隐含的适销性或适合特定用途的保证
* 更多细节请参见 GPL
*
* 您应该在收到本开源库的同时收到一份 GPL 的副本
* 如果没有，请参阅<https://www.gnu.org/licenses/>
*
* 额外注明：
* 本开源库使用 GPL3.0 开源许可证协议 以上许可申明为译文版本
* 许可申明英文版在 libraries/doc 文件夹下的 GPL3_permission_statement.txt 文件中
* 许可证副本在 libraries 文件夹下 即该文件夹下的 LICENSE 文件
* 欢迎各位使用并传播本程序 但修改内容时必须保留逐飞科技的版权声明（即本声明）
*
* 文件名称          cpu0_main
* 公司名称          成都逐飞科技有限公司
* 版本信息          查看 libraries/doc 文件夹内 version 文件 版本说明
* 开发环境          ADS v1.10.2
* 适用平台          TC377TP
* 店铺链接          https://seekfree.taobao.com/
*
* 修改记录
* 日期              作者                备注
* 2022-11-03       pudding            first version
********************************************************************************************************************/
#include "zf_common_headfile.h"
#pragma section all "cpu0_dsram"
// 将本语句与#pragma section all restore语句之间的全局变量都放在CPU0的RAM中

// 本例程是开源库空工程 可用作移植或者测试各类内外设
// 本例程是开源库空工程 可用作移植或者测试各类内外设
// 本例程是开源库空工程 可用作移植或者测试各类内外设

// **************************** 代码区域 ****************************

static soft_iic_info_struct soft_iic_ads;
static ads1115_t ads1115;

static void ADS1115_AppInit(void)
{
    // 1) 先初始化软 IIC
    // 这里 addr 参数只是占位，因为 ads1115_init() 会改成真正地址
    soft_iic_init(&soft_iic_ads,
                  0x48,
                  50,
                  P10_1,   // 你实际的 SCL
                  P10_3);  // 你实际的 SDA

    // 2) 初始化 ADS1115（设置 7bit 地址 + 默认 PGA/DR）
    ads1115_init(&ads1115, &soft_iic_ads, ADS1115_ADDR_GND);

    // 3) 可选：先配一次参数（你想固定量程/速率就配）
    ads1115_config(&ads1115,
                   ADS1115_MUX_AIN0_GND,
                   ADS1115_PGA_4_096V,
                   ADS1115_DR_128SPS,
                   ADS1115_MODE_SINGLESHOT);
}



int core0_main(void)
{
    clock_init();                   // 获取时钟频率<务必保留>
    debug_init();                   // 初始化默认调试串口
    // 此处编写用户代码 例如外设初始化代码等


    ADS1115_AppInit();
    ips200_init(IPS200_TYPE_SPI);
    ips200_clear();
    ips200_show_string(119,160,"Hello!");
    keys_init();


    // 此处编写用户代码 例如外设初始化代码等
    cpu_wait_event_ready();         // 等待所有核心初始化完毕
    while (TRUE)
    {
        // 此处编写需要循环执行的代码
//        static uint32 count = 0;    //计数
//        static bool mark_flag = 0;  //打印的标志位
        int16 raw;  //16位数字信号
        int32 mv;   //raw计算得到的电压信号  mv
        static int32_t position_int = 0;    //当前位置，整数形式
        static int32_t position_int_filt = 0;
        static float position_float = 0.0f;

//        uint8 key_num = key_scan();
//
//        // 只在“未采集中”响应按键，避免重复触发
//        if(key_num == 5 && mark_flag == 0)
//        {
//            mark_flag = 1;
//            count = 0;
//            printf("START:\n");     // 可选：标记一行开始
//        }


        if (ads1115_read_single_raw_blocking(&ads1115, ADS1115_MUX_AIN0_GND, &raw, 5000))
        {
            mv = ads1115_raw_to_mv(raw, ads1115.pga);
            ips200_show_int(0, 0, raw, 6);   // 举例：显示 raw
            ips200_show_int(0, 16, mv, 6);   // 显示 mV

            position_int = raw_to_pos_0p01cm(raw);

            position_int_filt = iir_filter_i32(position_int);   //滤波
            ips200_show_int(100,32,position_int_filt,6);

            position_float = (float)position_int_filt*0.01f;
            ips200_show_float(100,48,position_float,2,3);
            //进行标定的计数和打印
//            if(mark_flag)
//            {
//                printf("%d", raw);
//                count++;
//
//                if(count < 100)
//                {
//                    printf(",");
//                }
//                else
//                {
//                    printf("\n");          // 结束换行
//                    mark_flag = 0;
//                    count = 0;
//                    printf("END\n");   // 可选
//                }
//
//                system_delay_ms(10);
//            }


        }
        else
        {
            ips200_show_string(0, 32, "ADS1115 TIMEOUT");
        }



        // 此处编写需要循环执行的代码
    }
}

#pragma section all restore
// **************************** 代码区域 ****************************

