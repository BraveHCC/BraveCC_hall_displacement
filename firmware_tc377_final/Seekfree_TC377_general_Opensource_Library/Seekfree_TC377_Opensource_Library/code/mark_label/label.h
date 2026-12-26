#ifndef _LABEL_H_
#define _LABEL_H_

#include "zf_common_headfile.h"


#define POS_MAX_0P01CM   690   // 6.90 cm -> 690 * 0.01cm
#define POS_STEP_0P01CM  10    // 0.1 cm -> 10 * 0.01cm

#define RAW_TABLE_SIZE 70

extern const int32_t raw_table[RAW_TABLE_SIZE];


int32_t iir_filter_i32(int32_t in);
int32_t raw_to_pos_0p01cm(int32_t raw);



#endif
