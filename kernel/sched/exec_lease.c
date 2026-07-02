// SPDX-License-Identifier: GPL-2.0
/*
 * DomainLease-Linux scheduler execution lease scaffolding.
 *
 * This translation unit is intentionally inert. It gives
 * CONFIG_SCHED_EXEC_LEASE a build-visible kernel namespace without changing
 * scheduler behavior.
 *
 * The scaffold keeps all execution-lease objects opaque. No scheduler hook,
 * endpoint hook, monitor activation, task layout change, or user ABI lives here.
 */

#include <linux/sched_exec_lease.h>

/*
 * P1 object vocabulary.
 *
 * These layouts are private to this translation unit. Other scheduler code can
 * name the opaque types through sched_exec_lease.h, but cannot inspect or mint
 * authority by layout. Later patches may add reviewed constructors and hook
 * call sites; this file intentionally exposes none.
 */

enum sched_exec_validation_result {
	SCHED_EXEC_VALIDATION_ALLOW,
	SCHED_EXEC_VALIDATION_RETRY,
	SCHED_EXEC_VALIDATION_INELIGIBLE,
	SCHED_EXEC_VALIDATION_QUARANTINE,
};

/*
 * Linux-local domain shadow. This is only a label holder for future prototype
 * integration. It is not a monitor-backed DomainTag and is not proof that a
 * task may execute.
 */
struct sched_exec_domain {
	sched_exec_domain_id_t		id;
	sched_exec_epoch_t		epoch;
	sched_exec_generation_t		generation;
};

/*
 * Runnable authority placeholder. This must not absorb spawn, thread-control,
 * endpoint, memory, device, or budget-minting authority.
 */
struct sched_exec_grant {
	sched_exec_domain_id_t		owner;
	sched_exec_epoch_t		epoch;
	sched_exec_generation_t		generation;
};

/*
 * CPU-time accounting placeholder. Budget ownership stays separate from the
 * runnable grant so future code can validate "may run" and "may spend this CPU
 * budget" independently.
 */
struct sched_budget_ctx {
	sched_exec_domain_id_t		owner;
	sched_exec_epoch_t		epoch;
	sched_exec_budget_amount_t	period_ns;
	sched_exec_budget_amount_t	budget_ns;
	sched_exec_budget_amount_t	remaining_ns;
};

/*
 * Frozen-use placeholder. A future enqueue path may produce an immutable lease
 * from a grant and a budget context. P1 never creates one at runtime.
 */
struct sched_exec_lease {
	sched_exec_domain_id_t		domain;
	sched_exec_epoch_t		domain_epoch;
	sched_exec_generation_t		task_generation;
	sched_exec_generation_t		grant_generation;
};

static inline enum sched_exec_validation_result
sched_exec_allow_all_validation(void)
{
	return SCHED_EXEC_VALIDATION_ALLOW;
}
