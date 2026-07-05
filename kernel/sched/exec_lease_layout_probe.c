// SPDX-License-Identifier: GPL-2.0
/*
 * Build-only DomainLease-Linux scheduler layout probe.
 *
 * This translation unit is compiled only when
 * CONFIG_SCHED_EXEC_LEASE_LAYOUT_PROBE is explicitly enabled. It exposes
 * object-local symbol sizes that validation scripts can read from the object
 * file. It does not define runtime behavior, exported symbols, ABI, monitor
 * calls, or scheduler policy.
 */

#include <linux/sched.h>
#include <linux/stddef.h>

#include "sched.h"

#define SCHED_EXEC_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_SIZE_PROBE(name, expr) \
	char name##_size[sizeof(expr)]

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity,
		      struct sched_entity);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_run_node,
			struct sched_entity, run_node);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_run_node,
		      ((struct sched_entity *)0)->run_node);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_min_vruntime,
			struct sched_entity, min_vruntime);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_min_vruntime,
		      ((struct sched_entity *)0)->min_vruntime);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_vruntime,
			struct sched_entity, vruntime);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_vruntime,
		      ((struct sched_entity *)0)->vruntime);

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_cfs_rq, struct cfs_rq);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_cfs_rq_tasks_timeline,
			struct cfs_rq, tasks_timeline);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_cfs_rq_tasks_timeline,
		      ((struct cfs_rq *)0)->tasks_timeline);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_cfs_rq_curr,
			struct cfs_rq, curr);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_cfs_rq_curr,
		      ((struct cfs_rq *)0)->curr);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_cfs_rq_next,
			struct cfs_rq, next);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_cfs_rq_next,
		      ((struct cfs_rq *)0)->next);

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq, struct rq);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_nr_running,
			struct rq, nr_running);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_nr_running,
		      ((struct rq *)0)->nr_running);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_curr,
			struct rq, curr);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_curr,
		      ((struct rq *)0)->curr);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_cfs,
			struct rq, cfs);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_cfs,
		      ((struct rq *)0)->cfs);

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_task_struct,
		      struct task_struct);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_task_struct_sched_exec,
			struct task_struct, sched_exec);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_task_struct_sched_exec,
		      ((struct task_struct *)0)->sched_exec);
