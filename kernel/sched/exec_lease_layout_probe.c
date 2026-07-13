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

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_smp_cache_bytes,
		      char[SMP_CACHE_BYTES]);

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
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_group_node,
			struct sched_entity, group_node);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_group_node,
		      ((struct sched_entity *)0)->group_node);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_on_rq,
			struct sched_entity, on_rq);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_on_rq,
		      ((struct sched_entity *)0)->on_rq);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_sched_delayed,
			struct sched_entity, sched_delayed);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_sched_delayed,
		      ((struct sched_entity *)0)->sched_delayed);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_rel_deadline,
			struct sched_entity, rel_deadline);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_rel_deadline,
		      ((struct sched_entity *)0)->rel_deadline);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_custom_slice,
			struct sched_entity, custom_slice);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_custom_slice,
		      ((struct sched_entity *)0)->custom_slice);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_exec_start,
			struct sched_entity, exec_start);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_exec_start,
		      ((struct sched_entity *)0)->exec_start);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_avg,
			struct sched_entity, avg);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_avg,
		      ((struct sched_entity *)0)->avg);
#ifdef CONFIG_SCHED_EXEC_LEASE_LAYOUT_CANDIDATE
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_summary_valid,
			struct sched_entity, sched_exec_summary_valid);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_summary_valid,
		      ((struct sched_entity *)0)->sched_exec_summary_valid);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_sched_entity_summary_min,
			struct sched_entity, sched_exec_min_fresh_vruntime);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_sched_entity_summary_min,
		      ((struct sched_entity *)0)->sched_exec_min_fresh_vruntime);
#endif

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
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_ttwu_pending,
			struct rq, ttwu_pending);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_ttwu_pending,
		      ((struct rq *)0)->ttwu_pending);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_cpu_capacity,
			struct rq, cpu_capacity);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_cpu_capacity,
		      ((struct rq *)0)->cpu_capacity);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_nr_switches,
			struct rq, nr_switches);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_nr_switches,
		      ((struct rq *)0)->nr_switches);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_lock,
			struct rq, __lock);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_lock,
		      ((struct rq *)0)->__lock);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_clock_task,
			struct rq, clock_task);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_clock_task,
		      ((struct rq *)0)->clock_task);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_balance_callback,
			struct rq, balance_callback);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_balance_callback,
		      ((struct rq *)0)->balance_callback);
#ifdef CONFIG_SCHED_EXEC_LEASE_LAYOUT_CANDIDATE
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_built_generation,
			struct rq, sched_exec_built_generation);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_built_generation,
		      ((struct rq *)0)->sched_exec_built_generation);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_rq_summary_state,
			struct rq, sched_exec_summary_state);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_rq_summary_state,
		      ((struct rq *)0)->sched_exec_summary_state);
#endif

SCHED_EXEC_SIZE_PROBE(sched_exec_lp_task_struct,
		      struct task_struct);
SCHED_EXEC_OFFSET_PROBE(sched_exec_lp_task_struct_sched_exec,
			struct task_struct, sched_exec);
SCHED_EXEC_SIZE_PROBE(sched_exec_lp_task_struct_sched_exec,
		      ((struct task_struct *)0)->sched_exec);
