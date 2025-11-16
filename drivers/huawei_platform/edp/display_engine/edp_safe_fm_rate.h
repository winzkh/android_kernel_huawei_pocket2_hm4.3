#ifndef __EDP_SAFE_FRM_RATE_
#define __EDP_SAFE_FRM_RATE_

#include "display_engine_info.h"
#include "dkmd_dfr_interface.h"
#include "dkmd_lcd_interface.h"

int display_engine_set_safe_frame_rate(struct display_engine_param* de_param);
int edp_safe_frm_rate_ctrl(const struct sfr_info *sfr_info);
#endif