//utf-8
#ifndef EDA_CORE_H
#define EDA_CORE_H

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "eda_event.h"
#include "eda_list.h"
#include "eda_fsm.h"
#include "eda_bus.h"
#include "eda_softtimer.h"
#include "eda_device.h"

void eda_idle(void);
void eda_init(void);
void eda_run(void);
void eda_step(void);
void eda_cpu_init(uint32_t window_ticks);
uint32_t eda_cpu_usage(void);



#endif