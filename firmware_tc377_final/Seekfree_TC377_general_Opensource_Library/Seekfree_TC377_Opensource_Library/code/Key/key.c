#include "key.h"

void keys_init(void)
{
    gpio_init(Key_Press, GPI, 1, GPO_PUSH_PULL);
}
uint8 key_scan(void){

    if(gpio_get_level(Key_Press) == 0)
    {
       system_delay_ms(30);
       if(gpio_get_level(Key_Press) == 0)
       {
           return 5;
           system_delay_ms(30);
       }
    }

        return 0;

}
