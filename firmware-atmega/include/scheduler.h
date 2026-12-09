#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

#define SCHED_MAX_TASKS 8U

typedef void (*sched_task_fn)(void);

void     scheduler_init(void);
int8_t   scheduler_add(sched_task_fn fn, uint16_t period_ms, uint16_t delay_ms);
void     scheduler_tick(void);
void     scheduler_dispatch(void);
uint32_t scheduler_millis(void);

#endif /* SCHEDULER_H */
