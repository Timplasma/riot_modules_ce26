#ifndef FLIGHT_PLAN_TEST_MUTEX_H
#define FLIGHT_PLAN_TEST_MUTEX_H

typedef int mutex_t;

#define MUTEX_INIT 0

static inline void mutex_lock(mutex_t *mutex)
{
	(void)mutex;
}

static inline void mutex_unlock(mutex_t *mutex)
{
	(void)mutex;
}

#endif
