// SPDX-License-Identifier: GPL-2.0
/*
 * DomainLease-Linux scheduler execution lease scaffolding.
 *
 * This translation unit is intentionally inert. It gives
 * CONFIG_SCHED_EXEC_LEASE a build-visible kernel namespace without changing
 * scheduler behavior.
 *
 * The scaffold keeps all execution-lease objects opaque. No scheduler hook,
 * endpoint hook, monitor activation, or user ABI lives here. The task-local
 * identity shadow added by P2 is Linux-local state only and does not grant or
 * enforce authority.
 *
 * P5A0.P1 is a source-contract boundary only. It must not add runtime status
 * publication, denied receipts, monitor transitions, allocation, locking,
 * refcount transfer, public ABI, or behavior-visible lifecycle changes.
 */

#include <linux/sched.h>
#include <linux/sched_exec_lease.h>

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE
#include <linux/cpumask.h>
#include <linux/irq_work.h>
#include <linux/list.h>
#include <linux/refcount.h>
#include <linux/stddef.h>
#include <linux/workqueue.h>
#include <linux/xarray.h>

#include "sched.h"
#endif

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_KUNIT_TEST
#include <kunit/test.h>

#include <linux/completion.h>
#include <linux/kthread.h>
#include <linux/rcupdate.h>
#include <linux/slab.h>

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST
#include <linux/sched/clock.h>
#include <linux/sort.h>
#endif
#endif

/*
 * P1 object vocabulary.
 *
 * These layouts are private to this translation unit. Other scheduler code can
 * name the opaque types through sched_exec_lease.h, but cannot inspect or mint
 * authority by layout. Later patches may add reviewed constructors and hook
 * call sites; this file intentionally exposes none.
 */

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

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE
/*
 * P5A-R4 E2 private layout candidate.
 *
 * These objects and probes are build-only measurement material. No object is
 * constructed, initialized, queued, published, or attached to a scheduler
 * structure. The key is a Linux-local projection label, not authority.
 */
#define SCHED_EXEC_R4_B_MAX	64
#define SCHED_EXEC_R4_PRIVATE_RQ_LIMIT	65536

enum sched_exec_r4_bucket_state {
	SCHED_EXEC_R4_BUCKET_FRESH,
	SCHED_EXEC_R4_BUCKET_STALE,
	SCHED_EXEC_R4_BUCKET_BLOCKED,
	SCHED_EXEC_R4_BUCKET_RETIRING,
};

struct sched_exec_r4_bucket_key {
	sched_exec_domain_id_t		domain_id;
	sched_exec_epoch_t		domain_epoch;
	u64				sched_context_id;
	u64				budget_root_id;
	sched_exec_generation_t		grant_generation_class;
	sched_exec_generation_t		memory_view_generation;
	u64				placement_class;
	u64				selector_generation;
};

struct sched_exec_r4_bucket {
	struct sched_exec_r4_bucket_key	key;
	raw_spinlock_t			membership_lock;
	refcount_t			refs;
	u32				state;
	u32				flags;
	u64				generation;
	u64				membership_sequence;
	cpumask_var_t			active_rqs;
	struct xarray			projections;
	struct work_struct		notifier_work;
	u64				target_generation;
	u64				pass_generation;
	u64				pass_membership_sequence;
	int				next_cpu_cursor;
	u8				restart_required;
	u8				notifier_owned;
	u16				reserved;
	struct rcu_head			rcu;
};

struct sched_exec_r4_projection {
	struct cfs_rq			inner_cfs_rq;
	struct sched_entity		outer_entity;
	struct list_head			dirty_node;
	struct sched_exec_r4_bucket	*bucket;
	struct rq			*rq;
	u64				observed_generation;
	u64				desired_generation;
	refcount_t			refs;
	u32				contributions;
	u32				cpu;
	u8				state;
	u8				dirty_owned;
	u16				reserved;
};

struct sched_exec_r4_rq_state {
	struct cfs_rq			outer_cfs_rq;
	struct irq_work			dispatch_irq_work;
	struct work_struct		recovery_work;
	struct list_head			dirty_head;
	u64				latest_generation;
	u32				dirty_depth;
	u32				cpu;
	u8				initialized;
	u8				accepting;
	u8				recovery_owned;
	u8				reserved;
};

/*
 * Array sizes encode layout values in the ELF symbol table. They have no
 * readers or relocations and disappear completely when the option is off.
 */
#define SCHED_EXEC_R4_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_R4_SIZE_PROBE(name, type) \
	char name##_size[sizeof(type)]

#define SCHED_EXEC_R4_VALUE_PROBE(name, value) \
	char name##_value[(value)]

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_key,
			 struct sched_exec_r4_bucket_key);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_domain_id,
			   struct sched_exec_r4_bucket_key, domain_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_domain_epoch,
			   struct sched_exec_r4_bucket_key, domain_epoch);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_sched_context_id,
			   struct sched_exec_r4_bucket_key, sched_context_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_budget_root_id,
			   struct sched_exec_r4_bucket_key, budget_root_id);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_grant_generation_class,
			   struct sched_exec_r4_bucket_key,
			   grant_generation_class);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_memory_view_generation,
			   struct sched_exec_r4_bucket_key,
			   memory_view_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_placement_class,
			   struct sched_exec_r4_bucket_key, placement_class);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_key_selector_generation,
			   struct sched_exec_r4_bucket_key,
			   selector_generation);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_bucket,
			 struct sched_exec_r4_bucket);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_key,
			   struct sched_exec_r4_bucket, key);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_membership_lock,
			   struct sched_exec_r4_bucket, membership_lock);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_refs,
			   struct sched_exec_r4_bucket, refs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_state,
			   struct sched_exec_r4_bucket, state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_flags,
			   struct sched_exec_r4_bucket, flags);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_generation,
			   struct sched_exec_r4_bucket, generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_membership_sequence,
			   struct sched_exec_r4_bucket,
			   membership_sequence);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_active_rqs,
			   struct sched_exec_r4_bucket, active_rqs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_projections,
			   struct sched_exec_r4_bucket, projections);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_notifier_work,
			   struct sched_exec_r4_bucket, notifier_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_target_generation,
			   struct sched_exec_r4_bucket,
			   target_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_pass_generation,
			   struct sched_exec_r4_bucket, pass_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_pass_membership_sequence,
			   struct sched_exec_r4_bucket,
			   pass_membership_sequence);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_next_cpu_cursor,
			   struct sched_exec_r4_bucket, next_cpu_cursor);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_restart_required,
			   struct sched_exec_r4_bucket, restart_required);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_notifier_owned,
			   struct sched_exec_r4_bucket, notifier_owned);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_bucket_rcu,
			   struct sched_exec_r4_bucket, rcu);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_projection,
			 struct sched_exec_r4_projection);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_inner_cfs_rq,
			   struct sched_exec_r4_projection,
			   inner_cfs_rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_outer_entity,
			   struct sched_exec_r4_projection,
			   outer_entity);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_dirty_node,
			   struct sched_exec_r4_projection, dirty_node);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_bucket,
			   struct sched_exec_r4_projection, bucket);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_rq,
			   struct sched_exec_r4_projection, rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_observed_generation,
			   struct sched_exec_r4_projection,
			   observed_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_desired_generation,
			   struct sched_exec_r4_projection,
			   desired_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_refs,
			   struct sched_exec_r4_projection, refs);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_contributions,
			   struct sched_exec_r4_projection,
			   contributions);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_cpu,
			   struct sched_exec_r4_projection, cpu);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_state,
			   struct sched_exec_r4_projection, state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_projection_dirty_owned,
			   struct sched_exec_r4_projection, dirty_owned);

SCHED_EXEC_R4_SIZE_PROBE(sched_exec_r4l_rq_state,
			 struct sched_exec_r4_rq_state);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_outer_cfs_rq,
			   struct sched_exec_r4_rq_state, outer_cfs_rq);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dispatch_irq_work,
			   struct sched_exec_r4_rq_state,
			   dispatch_irq_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_recovery_work,
			   struct sched_exec_r4_rq_state, recovery_work);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dirty_head,
			   struct sched_exec_r4_rq_state, dirty_head);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_latest_generation,
			   struct sched_exec_r4_rq_state,
			   latest_generation);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_dirty_depth,
			   struct sched_exec_r4_rq_state, dirty_depth);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_cpu,
			   struct sched_exec_r4_rq_state, cpu);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_initialized,
			   struct sched_exec_r4_rq_state, initialized);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_accepting,
			   struct sched_exec_r4_rq_state, accepting);
SCHED_EXEC_R4_OFFSET_PROBE(sched_exec_r4l_rq_state_recovery_owned,
			   struct sched_exec_r4_rq_state, recovery_owned);

SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_b_max,
			  SCHED_EXEC_R4_B_MAX);
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_key_alignment,
			  __alignof__(struct sched_exec_r4_bucket_key));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_bucket_alignment,
			  __alignof__(struct sched_exec_r4_bucket));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_projection_alignment,
			  __alignof__(struct sched_exec_r4_projection));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_rq_state_alignment,
			  __alignof__(struct sched_exec_r4_rq_state));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_worst_private_bytes_per_rq,
			  SCHED_EXEC_R4_B_MAX *
			  sizeof(struct sched_exec_r4_projection) +
			  sizeof(struct sched_exec_r4_rq_state));
SCHED_EXEC_R4_VALUE_PROBE(sched_exec_r4l_private_rq_limit,
			  SCHED_EXEC_R4_PRIVATE_RQ_LIMIT);
#endif /* CONFIG_SCHED_EXEC_LEASE_R4_LAYOUT_PROBE */

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_KUNIT_TEST
/*
 * Disposable R4-E3 synthetic protocol.  Nothing in this block is reachable
 * from an ordinary scheduler path.  In particular, the test rq below is not
 * a struct rq and the registry is private to one KUnit fixture.
 */
#define SCHED_EXEC_R4_TEST_MAX_RQS		2
#define SCHED_EXEC_R4_TEST_MAX_BUCKETS		65
#define SCHED_EXEC_R4_TEST_TIMEOUT		(15 * HZ)
#define SCHED_EXEC_R4_TEST_STRESS_ITERATIONS	2048
#define SCHED_EXEC_R4_TEST_DRAIN_ROUNDS		\
	(2 * SCHED_EXEC_R4_B_MAX + 2 * SCHED_EXEC_R4_TEST_MAX_RQS + 4)

enum sched_exec_r4_test_fault_site {
	SCHED_EXEC_R4_TEST_FAULT_NONE,
	SCHED_EXEC_R4_TEST_FAULT_WORKQUEUE_CREATE,
	SCHED_EXEC_R4_TEST_FAULT_BUCKET_CONTROL,
	SCHED_EXEC_R4_TEST_FAULT_ACTIVE_RQ_CPUMASK,
	SCHED_EXEC_R4_TEST_FAULT_RQ_STATE_SHELL,
	SCHED_EXEC_R4_TEST_FAULT_PROJECTION,
	SCHED_EXEC_R4_TEST_FAULT_XARRAY_RESERVE,
};

enum sched_exec_r4_test_contribution_class {
	SCHED_EXEC_R4_TEST_QUEUED,
	SCHED_EXEC_R4_TEST_DELAYED,
	SCHED_EXEC_R4_TEST_CURRENT,
	SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS,
};

struct sched_exec_r4_test_env;
struct sched_exec_r4_test_bucket;
struct sched_exec_r4_test_projection;

struct sched_exec_r4_test_rq {
	struct sched_exec_r4_rq_state layout;
	struct sched_exec_r4_test_env *environment;
	raw_spinlock_t lock;
	u32 id;
	u32 slots;
	u64 current_token;
	u64 request_sequence;
	u64 observed_request_sequence;
	u64 observation_sequence;
	u32 irq_callbacks;
	u32 recovery_invocations;
	bool queue_enabled;
	atomic_t work_queues;
	atomic_t work_starts;
	atomic_t work_running;
	bool hold_recovery_entry;
	bool hold_recovery_final;
	atomic_t hold_irq_callback;
	struct completion irq_callback_entered;
	struct completion recovery_entered;
	struct completion recovery_release;
	struct completion recovery_final;
	struct completion recovery_final_release;
#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST
	bool measure_irq_active;
	bool measure_irq_control;
	bool measure_irq_clock_error;
	bool measure_irq_irqs_disabled;
	u32 measure_irq_preempt_depth;
	int measure_irq_cpu;
	u32 measure_irq_operations;
	u64 measure_irq_elapsed_ns;
	struct completion measure_irq_done;
#endif
};

struct sched_exec_r4_test_projection {
	struct sched_exec_r4_projection layout;
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_rq *rq;
	u32 contribution[SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS];
	u32 task_refs;
	u32 contribution_refs;
	u32 dirty_refs;
	u32 notifier_refs;
	u32 callback_refs;
	bool prepared;
	bool neutral;
};

struct sched_exec_r4_test_bucket {
	struct sched_exec_r4_bucket layout;
	struct sched_exec_r4_test_env *environment;
	u32 id;
	u32 environment_index;
	u32 notifier_invocations;
	u32 notifier_projection_visits;
	bool published;
	bool notifier_running;
	bool queue_enabled;
	bool hold_notifier_entry;
	bool hold_notifier_after_reference;
	bool hold_notifier_before_owner_clear;
	bool hold_retire_after_block;
	bool rcu_callback_seen;
	struct completion notifier_entered;
	struct completion notifier_release;
	struct completion notifier_after_reference;
	struct completion notifier_reference_release;
	struct completion notifier_before_owner_clear;
	struct completion notifier_owner_clear_release;
	struct completion retire_blocked;
	struct completion retire_release;
	struct completion retire_before_grace;
	struct completion rcu_done;
};

struct sched_exec_r4_test_env {
	struct workqueue_struct *workqueue;
	struct sched_exec_r4_test_rq *rq[SCHED_EXEC_R4_TEST_MAX_RQS];
	struct sched_exec_r4_test_bucket
		*buckets[SCHED_EXEC_R4_TEST_MAX_BUCKETS];
	struct sched_exec_r4_test_bucket __rcu *registry;
	enum sched_exec_r4_test_fault_site fail_site;
	bool fail_consumed;
	u32 irq_queue_false;
	u32 work_queue_false_pending;
	u32 work_queue_false_running;
	u32 notifier_queue_false;
	u32 cancel_irq_pending;
	u32 cancel_work_pending;
	u32 cancel_work_running;
	u32 cancel_work_requeued;
	u32 protocol_errors;
	u32 rcu_callbacks;
};

struct sched_exec_r4_case_receipt {
	const char *case_name;
	const char *forced_schedule;
	const char *fault_site;
	u32 oracle_checkpoints;
	const char *terminal_reference_equation;
	const char *cleanup_outcome;
};

/* Plain expected-state record: no R4 private type appears here. */
struct sched_exec_r4_test_oracle {
	u64 bucket_generation;
	u64 membership_sequence;
	u64 desired_generation;
	u64 observed_generation;
	u64 request_sequence;
	u64 observed_request_sequence;
	u32 bucket_state;
	u32 bucket_refs;
	u32 projection_refs;
	u32 contributions;
	u32 queued;
	u32 delayed;
	u32 current_contributions;
	u32 rq_slots;
	u32 dirty_depth;
	u32 notifier_visits;
	bool active_bit;
	bool dirty_owned;
	bool recovery_owned;
	bool notifier_owned;
	bool rq_initialized;
	bool rq_accepting;
	bool neutral;
};

struct sched_exec_r4_test_gate_work {
	struct work_struct work;
	struct completion entered;
	struct completion release;
	struct completion done;
};

struct sched_exec_r4_test_retire_thread {
	struct sched_exec_r4_test_bucket *bucket;
	struct completion done;
	int result;
};

struct sched_exec_r4_test_reader_thread {
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *seen;
	struct completion entered;
	struct completion done;
	atomic_t release;
};

static void sched_exec_r4_dispatch_irq(struct irq_work *work);
static void sched_exec_r4_recovery_worker(struct work_struct *work);
static void sched_exec_r4_notifier_worker(struct work_struct *work);
static int sched_exec_r4_test_retire(struct sched_exec_r4_test_bucket *bucket);

static bool sched_exec_r4_test_wait(struct completion *completion)
{
	return wait_for_completion_timeout(completion,
					   SCHED_EXEC_R4_TEST_TIMEOUT) != 0;
}

static bool sched_exec_r4_test_fail(struct sched_exec_r4_test_env *environment,
				    enum sched_exec_r4_test_fault_site site)
{
	if (environment->fail_site != site || environment->fail_consumed)
		return false;

	environment->fail_consumed = true;
	return true;
}

static u32
sched_exec_r4_test_total(const struct sched_exec_r4_test_projection *projection)
{
	return projection->contribution[SCHED_EXEC_R4_TEST_QUEUED] +
	       projection->contribution[SCHED_EXEC_R4_TEST_DELAYED] +
	       projection->contribution[SCHED_EXEC_R4_TEST_CURRENT];
}

static bool
sched_exec_r4_test_work_pending(const struct sched_exec_r4_test_rq *rq)
{
	return atomic_read(&rq->work_queues) >
	       atomic_read(&rq->work_starts);
}

static void
sched_exec_r4_test_emit_receipt(struct kunit *test,
				const struct sched_exec_r4_case_receipt *receipt)
{
	kunit_info(test,
		   "R4_RECEIPT {\"case\":\"%s\",\"forced_schedule\":\"%s\",\"fault_site\":\"%s\",\"oracle_checkpoints\":%u,\"terminal_reference_equation\":\"%s\",\"cleanup_outcome\":\"%s\"}",
		   receipt->case_name, receipt->forced_schedule,
		   receipt->fault_site, receipt->oracle_checkpoints,
		   receipt->terminal_reference_equation,
		   receipt->cleanup_outcome);
}

static void sched_exec_r4_test_receipt(struct kunit *test,
				       const char *case_name,
				       const char *forced_schedule,
				       const char *fault_site,
				       u32 checkpoints)
{
	const struct sched_exec_r4_case_receipt receipt = {
		.case_name = case_name,
		.forced_schedule = forced_schedule,
		.fault_site = fault_site,
		.oracle_checkpoints = checkpoints,
		.terminal_reference_equation =
			"bucket+projection+contribution+dirty+notifier+callback+rcu",
		.cleanup_outcome = "drained",
	};

	sched_exec_r4_test_emit_receipt(test, &receipt);
}

static int sched_exec_r4_test_env_open(struct sched_exec_r4_test_env *environment,
				       enum sched_exec_r4_test_fault_site fail_site)
{
	memset(environment, 0, sizeof(*environment));
	environment->fail_site = fail_site;
	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_WORKQUEUE_CREATE))
		return -ENOMEM;

	environment->workqueue =
		alloc_workqueue("sched_exec_r4_kunit_wq",
				WQ_UNBOUND | WQ_HIGHPRI | WQ_MEM_RECLAIM, 1);
	return environment->workqueue ? 0 : -ENOMEM;
}

static void sched_exec_r4_test_release_gates(struct sched_exec_r4_test_env *environment)
{
	u32 i;

	for (i = 0; i < ARRAY_SIZE(environment->rq); i++) {
		struct sched_exec_r4_test_rq *rq = environment->rq[i];

		if (!rq)
			continue;
		atomic_set(&rq->hold_irq_callback, 0);
		rq->hold_recovery_entry = false;
		rq->hold_recovery_final = false;
		complete_all(&rq->recovery_release);
		complete_all(&rq->recovery_final_release);
	}
	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++) {
		struct sched_exec_r4_test_bucket *bucket =
			environment->buckets[i];

		if (!bucket)
			continue;
		bucket->hold_notifier_entry = false;
		bucket->hold_notifier_after_reference = false;
		bucket->hold_notifier_before_owner_clear = false;
		bucket->hold_retire_after_block = false;
		complete_all(&bucket->notifier_release);
		complete_all(&bucket->notifier_reference_release);
		complete_all(&bucket->notifier_owner_clear_release);
		complete_all(&bucket->retire_release);
	}
}

static void sched_exec_r4_test_env_close(void *data)
{
	struct sched_exec_r4_test_env *environment = data;
	u32 i;

	sched_exec_r4_test_release_gates(environment);
	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++)
		if (environment->buckets[i])
			sched_exec_r4_test_retire(environment->buckets[i]);

	if (environment->workqueue) {
		flush_workqueue(environment->workqueue);
		destroy_workqueue(environment->workqueue);
		environment->workqueue = NULL;
	}
	for (i = 0; i < ARRAY_SIZE(environment->rq); i++) {
		kfree(environment->rq[i]);
		environment->rq[i] = NULL;
	}
}

static struct sched_exec_r4_test_env *
sched_exec_r4_test_env_create(struct kunit *test,
			      enum sched_exec_r4_test_fault_site fail_site,
			      int *result)
{
	struct sched_exec_r4_test_env *environment;

	environment = kunit_kzalloc(test, sizeof(*environment), GFP_KERNEL);
	if (!environment) {
		*result = -ENOMEM;
		return NULL;
	}
	*result = sched_exec_r4_test_env_open(environment, fail_site);
	if (kunit_add_action_or_reset(test, sched_exec_r4_test_env_close,
				      environment)) {
		*result = -ENOMEM;
		return NULL;
	}
	return environment;
}

static struct sched_exec_r4_test_env *
sched_exec_r4_test_env_create_default(struct kunit *test, int *result)
{
	return sched_exec_r4_test_env_create(test,
				      SCHED_EXEC_R4_TEST_FAULT_NONE, result);
}

static int sched_exec_r4_test_rq_online(struct sched_exec_r4_test_env *environment, u32 id)
{
	struct sched_exec_r4_test_rq *rq;
	unsigned long flags;

	if (id >= ARRAY_SIZE(environment->rq))
		return -EINVAL;
	if (environment->rq[id]) {
		rq = environment->rq[id];
		raw_spin_lock_irqsave(&rq->lock, flags);
		if (rq->layout.dirty_depth ||
		    sched_exec_r4_test_work_pending(rq) ||
		    atomic_read(&rq->work_running)) {
			raw_spin_unlock_irqrestore(&rq->lock, flags);
			return -EBUSY;
		}
		rq->layout.latest_generation = 0;
		rq->layout.recovery_owned = 0;
		rq->queue_enabled = true;
		rq->layout.initialized = 1;
		/* accepting is the final release-published synthetic field. */
		smp_store_release(&rq->layout.accepting, 1);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		return 0;
	}
	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_RQ_STATE_SHELL))
		return -ENOMEM;

	rq = kzalloc_obj(*rq, GFP_KERNEL);
	if (!rq)
		return -ENOMEM;
	rq->environment = environment;
	rq->id = id;
	raw_spin_lock_init(&rq->lock);
	INIT_LIST_HEAD(&rq->layout.dirty_head);
	rq->layout.dispatch_irq_work =
		IRQ_WORK_INIT_HARD(sched_exec_r4_dispatch_irq);
	INIT_WORK(&rq->layout.recovery_work, sched_exec_r4_recovery_worker);
	init_completion(&rq->irq_callback_entered);
	init_completion(&rq->recovery_entered);
	init_completion(&rq->recovery_release);
	init_completion(&rq->recovery_final);
	init_completion(&rq->recovery_final_release);
#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST
	init_completion(&rq->measure_irq_done);
#endif
	atomic_set(&rq->hold_irq_callback, 0);
	atomic_set(&rq->work_queues, 0);
	atomic_set(&rq->work_starts, 0);
	atomic_set(&rq->work_running, 0);
	rq->layout.cpu = id;
	rq->queue_enabled = true;
	rq->current_token = 1;
	rq->layout.initialized = 1;
	/* Publish accepting only after the complete rq shell is initialized. */
	smp_store_release(&rq->layout.accepting, 1);
	environment->rq[id] = rq;
	return 0;
}

static int sched_exec_r4_test_bucket_create(struct sched_exec_r4_test_env *environment, u32 id,
					    struct sched_exec_r4_test_bucket **result)
{
	struct sched_exec_r4_test_bucket *bucket;
	u32 i;

	*result = NULL;
	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_BUCKET_CONTROL))
		return -ENOMEM;
	bucket = kzalloc_obj(*bucket, GFP_KERNEL);
	if (!bucket)
		return -ENOMEM;
	bucket->environment = environment;
	bucket->id = id;
	raw_spin_lock_init(&bucket->layout.membership_lock);
	refcount_set(&bucket->layout.refs, 1);
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
	bucket->layout.generation = 1;
	bucket->layout.target_generation = 1;
	bucket->layout.next_cpu_cursor = -1;
	xa_init(&bucket->layout.projections);
	INIT_WORK(&bucket->layout.notifier_work,
		  sched_exec_r4_notifier_worker);
	init_completion(&bucket->notifier_entered);
	init_completion(&bucket->notifier_release);
	init_completion(&bucket->notifier_after_reference);
	init_completion(&bucket->notifier_reference_release);
	init_completion(&bucket->notifier_before_owner_clear);
	init_completion(&bucket->notifier_owner_clear_release);
	init_completion(&bucket->retire_blocked);
	init_completion(&bucket->retire_release);
	init_completion(&bucket->retire_before_grace);
	init_completion(&bucket->rcu_done);
	bucket->queue_enabled = true;
	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_ACTIVE_RQ_CPUMASK) ||
	    !zalloc_cpumask_var(&bucket->layout.active_rqs, GFP_KERNEL)) {
		xa_destroy(&bucket->layout.projections);
		kfree(bucket);
		return -ENOMEM;
	}

	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++) {
		if (environment->buckets[i])
			continue;
		environment->buckets[i] = bucket;
		bucket->environment_index = i;
		*result = bucket;
		return 0;
	}
	free_cpumask_var(bucket->layout.active_rqs);
	xa_destroy(&bucket->layout.projections);
	kfree(bucket);
	return -ENOSPC;
}

static struct sched_exec_r4_test_projection *
sched_exec_r4_test_lookup(struct sched_exec_r4_test_bucket *bucket, u32 rq_id)
{
	return xa_load(&bucket->layout.projections, rq_id);
}

static int sched_exec_r4_test_prepare(struct sched_exec_r4_test_env *environment,
				      struct sched_exec_r4_test_bucket *bucket,
	struct sched_exec_r4_test_rq *rq,
	struct sched_exec_r4_test_projection **result)
{
	struct sched_exec_r4_test_projection *projection;
	unsigned long flags;
	void *old;
	int ret;

	*result = NULL;
	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_PROJECTION))
		return -ENOMEM;
	projection = kzalloc_obj(*projection, GFP_KERNEL);
	if (!projection)
		return -ENOMEM;
	projection->environment = environment;
	projection->bucket = bucket;
	projection->rq = rq;
	projection->layout.bucket = &bucket->layout;
	projection->layout.rq = NULL;
	projection->layout.cpu = rq->id;
	projection->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
	projection->neutral = true;
	INIT_LIST_HEAD(&projection->layout.dirty_node);
	refcount_set(&projection->layout.refs, 1);

	if (sched_exec_r4_test_fail(environment,
				    SCHED_EXEC_R4_TEST_FAULT_XARRAY_RESERVE)) {
		kfree(projection);
		return -ENOMEM;
	}
	ret = xa_reserve(&bucket->layout.projections, rq->id, GFP_KERNEL);
	if (ret) {
		kfree(projection);
		return -ENOMEM;
	}
	old = xa_store(&bucket->layout.projections, rq->id, projection,
		       GFP_KERNEL);
	ret = xa_err(old);
	if (ret) {
		xa_release(&bucket->layout.projections, rq->id);
		kfree(projection);
		return ret;
	}
	if (old) {
		xa_store(&bucket->layout.projections, rq->id, old, GFP_KERNEL);
		kfree(projection);
		return -EEXIST;
	}

	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	/* Pair with online's final accepting publication. */
	if (!smp_load_acquire(&rq->layout.accepting)) {
		ret = -ESHUTDOWN;
		goto unlock_erase;
	}
	if (rq->slots >= SCHED_EXEC_R4_B_MAX) {
		ret = -ENOSPC;
		goto unlock_erase;
	}
	if (sched_exec_r4_test_lookup(bucket, rq->id) != projection) {
		ret = -EEXIST;
		goto unlock_erase;
	}
	rq->slots++;
	projection->prepared = true;
	*result = projection;
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	return 0;

unlock_erase:
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	if (sched_exec_r4_test_lookup(bucket, rq->id) == projection)
		xa_erase(&bucket->layout.projections, rq->id);
	kfree(projection);
	return ret;
}

static bool sched_exec_r4_test_dirty_locked(struct sched_exec_r4_test_projection *projection)
{
	struct sched_exec_r4_test_rq *rq = projection->rq;

	lockdep_assert_held(&rq->lock);
	lockdep_assert_irqs_disabled();
	if (projection->layout.dirty_owned)
		return false;
	if (rq->layout.dirty_depth >= SCHED_EXEC_R4_B_MAX) {
		projection->environment->protocol_errors++;
		return false;
	}
	list_add_tail(&projection->layout.dirty_node,
		      &rq->layout.dirty_head);
	projection->layout.dirty_owned = 1;
	rq->layout.dirty_depth++;
	projection->dirty_refs++;
	refcount_inc(&projection->layout.refs);
	return true;
}

static bool sched_exec_r4_test_kick_locked(struct sched_exec_r4_test_projection *projection)
{
	struct sched_exec_r4_test_env *environment = projection->environment;
	struct sched_exec_r4_test_rq *rq = projection->rq;
	bool queued;

	lockdep_assert_held(&rq->lock);
	lockdep_assert_irqs_disabled();
	if (!rq->queue_enabled || !rq->layout.accepting)
		return false;
	sched_exec_r4_test_dirty_locked(projection);
	rq->layout.latest_generation =
		max(rq->layout.latest_generation,
		    projection->layout.desired_generation);
	if (!rq->layout.recovery_owned)
		rq->layout.recovery_owned = 1;
	queued = irq_work_queue(&rq->layout.dispatch_irq_work);
	if (!queued)
		/* False itself proves a live coalesced irq-work owner. */
		environment->irq_queue_false++;
	return queued;
}

static int sched_exec_r4_test_add(struct sched_exec_r4_test_projection *projection,
				  enum sched_exec_r4_test_contribution_class class)
{
	struct sched_exec_r4_test_bucket *bucket = projection->bucket;
	struct sched_exec_r4_test_rq *rq = projection->rq;
	unsigned long flags;
	u32 old_total;

	if (class >= SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS)
		return -EINVAL;
	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!rq->layout.accepting || !rq->queue_enabled ||
	    !bucket->queue_enabled ||
	    bucket->layout.state == SCHED_EXEC_R4_BUCKET_BLOCKED ||
	    bucket->layout.state == SCHED_EXEC_R4_BUCKET_RETIRING) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		return -ESHUTDOWN;
	}
	old_total = sched_exec_r4_test_total(projection);
	projection->contribution[class]++;
	projection->layout.contributions++;
	projection->task_refs++;
	projection->contribution_refs++;
	projection->neutral = false;
	refcount_inc(&bucket->layout.refs);
	refcount_inc(&projection->layout.refs);
	refcount_inc(&projection->layout.refs);
	if (!old_total) {
		cpumask_set_cpu(rq->id, bucket->layout.active_rqs);
		bucket->layout.membership_sequence++;
	}
	projection->layout.desired_generation = bucket->layout.generation;
	sched_exec_r4_test_kick_locked(projection);
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	return 0;
}

static int sched_exec_r4_test_remove(struct sched_exec_r4_test_projection *projection,
				     enum sched_exec_r4_test_contribution_class class)
{
	struct sched_exec_r4_test_bucket *bucket = projection->bucket;
	struct sched_exec_r4_test_rq *rq = projection->rq;
	unsigned long flags;

	if (class >= SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS)
		return -EINVAL;
	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!projection->contribution[class]) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		return -ENOENT;
	}
	projection->contribution[class]--;
	projection->layout.contributions--;
	projection->task_refs--;
	projection->contribution_refs--;
	refcount_dec(&bucket->layout.refs);
	refcount_dec(&projection->layout.refs);
	refcount_dec(&projection->layout.refs);
	if (!sched_exec_r4_test_total(projection)) {
		cpumask_clear_cpu(rq->id, bucket->layout.active_rqs);
		bucket->layout.membership_sequence++;
		projection->neutral = true;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	return 0;
}

static void sched_exec_r4_test_settle_locked(struct sched_exec_r4_test_projection *projection)
{
	struct sched_exec_r4_test_bucket *bucket = projection->bucket;
	struct sched_exec_r4_test_rq *rq = projection->rq;
	u32 class;

	lockdep_assert_held(&rq->lock);
	lockdep_assert_held(&bucket->layout.membership_lock);
	for (class = 0; class < SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS;
	     class++) {
		while (projection->contribution[class]) {
			projection->contribution[class]--;
			projection->layout.contributions--;
			projection->task_refs--;
			projection->contribution_refs--;
			refcount_dec(&bucket->layout.refs);
			refcount_dec(&projection->layout.refs);
			refcount_dec(&projection->layout.refs);
		}
	}
	if (cpumask_test_cpu(rq->id, bucket->layout.active_rqs)) {
		cpumask_clear_cpu(rq->id, bucket->layout.active_rqs);
		bucket->layout.membership_sequence++;
	}
	projection->neutral = true;
}

static void sched_exec_r4_test_mark_fresh_locked(struct sched_exec_r4_test_bucket *bucket)
{
	struct sched_exec_r4_test_projection *projection;
	unsigned long index;

	lockdep_assert_held(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_R4_BUCKET_BLOCKED ||
	    bucket->layout.state == SCHED_EXEC_R4_BUCKET_RETIRING)
		return;
	xa_for_each(&bucket->layout.projections, index, projection) {
		if (!sched_exec_r4_test_total(projection))
			continue;
		if (projection->layout.observed_generation !=
		    projection->layout.desired_generation) {
			bucket->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
			return;
		}
	}
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_FRESH;
}

static void sched_exec_r4_test_dispatch_one(struct sched_exec_r4_test_rq *rq)
{
	struct sched_exec_r4_test_env *environment = rq->environment;
	bool queued;

	queued = queue_work(environment->workqueue,
			    &rq->layout.recovery_work);
	if (queued)
		atomic_inc(&rq->work_queues);
	else if (sched_exec_r4_test_work_pending(rq))
		environment->work_queue_false_pending++;
	else if (atomic_read(&rq->work_running))
		environment->work_queue_false_running++;
	else
		/* The coalesced owner completed before this diagnostic read. */
		environment->work_queue_false_running++;
}

static void sched_exec_r4_dispatch_irq(struct irq_work *work)
{
	struct sched_exec_r4_rq_state *layout =
		container_of(work, struct sched_exec_r4_rq_state,
			     dispatch_irq_work);
	struct sched_exec_r4_test_rq *rq =
		container_of(layout, struct sched_exec_r4_test_rq, layout);
	struct sched_exec_r4_test_env *environment = rq->environment;
#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST
	u64 start = 0, end = 0;
#endif

	rq->irq_callbacks++;
	if (!irq_work_is_hard(work))
		environment->protocol_errors++;
	if (atomic_read(&rq->hold_irq_callback)) {
		complete(&rq->irq_callback_entered);
		while (atomic_read(&rq->hold_irq_callback))
			cpu_relax();
	}

	/* Dispatch only: no scheduler lock, allocation, repair, or waiting. */
#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST
	if (READ_ONCE(rq->measure_irq_active))
		start = local_clock();
	if (READ_ONCE(rq->measure_irq_active) &&
	    READ_ONCE(rq->measure_irq_control)) {
		barrier();
	} else {
		sched_exec_r4_test_dispatch_one(rq);
	}
	if (READ_ONCE(rq->measure_irq_active)) {
		end = local_clock();
		rq->measure_irq_clock_error = end < start;
		rq->measure_irq_irqs_disabled = irqs_disabled();
		rq->measure_irq_preempt_depth = preempt_count();
		rq->measure_irq_cpu = raw_smp_processor_id();
		rq->measure_irq_elapsed_ns = end >= start ? end - start : 0;
		rq->measure_irq_operations = rq->measure_irq_control ? 0 : 1;
		complete(&rq->measure_irq_done);
	}
#else
	sched_exec_r4_test_dispatch_one(rq);
#endif
}

static void
sched_exec_r4_test_request_current_locked(struct sched_exec_r4_test_rq *rq)
{
	lockdep_assert_held(&rq->lock);
	lockdep_assert_irqs_disabled();
	rq->request_sequence++;
}

static bool
sched_exec_r4_test_recover_one_locked(struct sched_exec_r4_test_rq *rq)
{
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_projection *projection_layout;

	lockdep_assert_held(&rq->lock);
	lockdep_assert_irqs_disabled();
	if (list_empty(&rq->layout.dirty_head))
		return false;

	projection_layout = list_first_entry(&rq->layout.dirty_head,
					     struct sched_exec_r4_projection,
					     dirty_node);
	projection = container_of(projection_layout,
				  struct sched_exec_r4_test_projection, layout);
	list_del_init(&projection->layout.dirty_node);
	projection->layout.dirty_owned = 0;
	rq->layout.dirty_depth--;
	projection->dirty_refs--;
	refcount_dec(&projection->layout.refs);
	raw_spin_lock(&projection->bucket->layout.membership_lock);
	if (rq->layout.accepting && rq->queue_enabled &&
	    projection->bucket->queue_enabled &&
	    sched_exec_r4_test_total(projection) &&
	    projection->bucket->layout.state !=
		SCHED_EXEC_R4_BUCKET_RETIRING &&
	    projection->bucket->layout.state !=
		SCHED_EXEC_R4_BUCKET_BLOCKED) {
		if (projection->contribution[SCHED_EXEC_R4_TEST_CURRENT] &&
		    projection->layout.observed_generation !=
			projection->layout.desired_generation)
			sched_exec_r4_test_request_current_locked(rq);
		projection->layout.observed_generation =
			projection->layout.desired_generation;
		projection->layout.state = SCHED_EXEC_R4_BUCKET_FRESH;
	} else {
		projection->layout.state = SCHED_EXEC_R4_BUCKET_BLOCKED;
	}
	sched_exec_r4_test_mark_fresh_locked(projection->bucket);
	raw_spin_unlock(&projection->bucket->layout.membership_lock);
	return true;
}

static void sched_exec_r4_recovery_worker(struct work_struct *work)
{
	struct sched_exec_r4_rq_state *layout =
		container_of(work, struct sched_exec_r4_rq_state, recovery_work);
	struct sched_exec_r4_test_rq *rq =
		container_of(layout, struct sched_exec_r4_test_rq, layout);
	struct sched_exec_r4_test_env *environment = rq->environment;
	unsigned long flags;
	bool queue_more;

	atomic_inc(&rq->work_starts);
	atomic_set(&rq->work_running, 1);
	raw_spin_lock_irqsave(&rq->lock, flags);
	rq->recovery_invocations++;
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	if (READ_ONCE(rq->hold_recovery_entry)) {
		complete(&rq->recovery_entered);
		if (!sched_exec_r4_test_wait(&rq->recovery_release))
			environment->protocol_errors++;
		WRITE_ONCE(rq->hold_recovery_entry, false);
	}

	raw_spin_lock_irqsave(&rq->lock, flags);
	sched_exec_r4_test_recover_one_locked(rq);
	raw_spin_unlock_irqrestore(&rq->lock, flags);

	if (READ_ONCE(rq->hold_recovery_final)) {
		complete(&rq->recovery_final);
		if (!sched_exec_r4_test_wait(&rq->recovery_final_release))
			environment->protocol_errors++;
		WRITE_ONCE(rq->hold_recovery_final, false);
	}

	raw_spin_lock_irqsave(&rq->lock, flags);
	queue_more = !list_empty(&rq->layout.dirty_head) &&
		     rq->queue_enabled && rq->layout.accepting;
	if (!queue_more)
		rq->layout.recovery_owned = 0;
	atomic_set(&rq->work_running, 0);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	/*
	 * Requeue the single ordinary-work owner directly.  Routing this handoff
	 * through irq_work can lose progress when the hard-IRQ callback has
	 * already observed queue_work() == false for this running worker while a
	 * simultaneous irq_work_queue() coalesces with that callback.  A work item
	 * may queue itself after its pending bit is cleared; queue_work() == false
	 * here therefore still proves that the one non-reentrant owner is pending.
	 */
	if (queue_more)
		sched_exec_r4_test_dispatch_one(rq);
}

static void sched_exec_r4_test_queue_notifier(struct sched_exec_r4_test_bucket *bucket)
{
	struct sched_exec_r4_test_env *environment = bucket->environment;
	bool queued;

	queued = queue_work(environment->workqueue,
			    &bucket->layout.notifier_work);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!queued)
		/* False itself proves a live coalesced notifier owner. */
		environment->notifier_queue_false++;
	raw_spin_unlock(&bucket->layout.membership_lock);
}

static int
sched_exec_r4_test_publish_locked(struct sched_exec_r4_test_bucket *bucket,
				  bool *queue)
{
	lockdep_assert_held(&bucket->layout.membership_lock);
	*queue = false;
	if (!bucket->queue_enabled ||
	    bucket->layout.state == SCHED_EXEC_R4_BUCKET_RETIRING)
		return -ESHUTDOWN;
	if (bucket->layout.generation >= U64_MAX - 1) {
		bucket->layout.generation = U64_MAX;
		bucket->layout.state = SCHED_EXEC_R4_BUCKET_BLOCKED;
		bucket->queue_enabled = false;
		return -EOVERFLOW;
	}
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
	/* Readers may consume the frozen state after acquiring generation. */
	smp_store_release(&bucket->layout.generation,
			  bucket->layout.generation + 1);
	bucket->layout.target_generation = bucket->layout.generation;
	if (bucket->layout.notifier_owned) {
		bucket->layout.restart_required = 1;
	} else {
		bucket->layout.notifier_owned = 1;
		refcount_inc(&bucket->layout.refs);
		*queue = true;
	}
	return 0;
}

static int sched_exec_r4_test_publish(struct sched_exec_r4_test_bucket *bucket)
{
	bool queue;
	int ret;

	raw_spin_lock(&bucket->layout.membership_lock);
	ret = sched_exec_r4_test_publish_locked(bucket, &queue);
	raw_spin_unlock(&bucket->layout.membership_lock);
	if (!ret && queue)
		sched_exec_r4_test_queue_notifier(bucket);
	return ret;
}

static bool
sched_exec_r4_test_notifier_quantum(struct sched_exec_r4_test_bucket *bucket)
{
	struct sched_exec_r4_test_env *environment = bucket->environment;
	struct sched_exec_r4_test_projection *projection = NULL;
	u64 pass_generation = 0;
	unsigned int cpu;
	bool queue_next = false;

	raw_spin_lock(&bucket->layout.membership_lock);
	if (!bucket->layout.notifier_owned || !bucket->queue_enabled) {
		bucket->notifier_running = false;
		raw_spin_unlock(&bucket->layout.membership_lock);
		return false;
	}
	if (!bucket->layout.pass_generation ||
	    bucket->layout.restart_required) {
		bucket->layout.pass_generation =
			bucket->layout.target_generation;
		bucket->layout.pass_membership_sequence =
			bucket->layout.membership_sequence;
		bucket->layout.next_cpu_cursor = -1;
		bucket->layout.restart_required = 0;
	}
	pass_generation = bucket->layout.pass_generation;
	cpu = cpumask_next(bucket->layout.next_cpu_cursor,
			   bucket->layout.active_rqs);
	if (cpu < nr_cpu_ids) {
		projection = sched_exec_r4_test_lookup(bucket, cpu);
		bucket->layout.next_cpu_cursor = cpu;
		if (!projection ||
		    !refcount_inc_not_zero(&projection->layout.refs)) {
			environment->protocol_errors++;
			projection = NULL;
		} else {
			projection->notifier_refs++;
			bucket->notifier_projection_visits++;
		}
		raw_spin_unlock(&bucket->layout.membership_lock);

		if (projection &&
		    READ_ONCE(bucket->hold_notifier_after_reference)) {
			complete(&bucket->notifier_after_reference);
			if (!sched_exec_r4_test_wait(&bucket->notifier_reference_release))
				environment->protocol_errors++;
			WRITE_ONCE(bucket->hold_notifier_after_reference, false);
		}
		if (projection) {
			struct sched_exec_r4_test_rq *rq = projection->rq;
			unsigned long flags;

			raw_spin_lock_irqsave(&rq->lock, flags);
			if (rq->layout.accepting && rq->queue_enabled &&
			    sched_exec_r4_test_total(projection) &&
			    projection->bucket == bucket) {
				projection->layout.desired_generation =
					pass_generation;
				sched_exec_r4_test_kick_locked(projection);
			}
			raw_spin_unlock_irqrestore(&rq->lock, flags);
			raw_spin_lock(&bucket->layout.membership_lock);
			projection->notifier_refs--;
			refcount_dec(&projection->layout.refs);
			raw_spin_unlock(&bucket->layout.membership_lock);
		}
		queue_next = true;
	} else {
		raw_spin_unlock(&bucket->layout.membership_lock);
		if (READ_ONCE(bucket->hold_notifier_before_owner_clear)) {
			complete(&bucket->notifier_before_owner_clear);
			if (!sched_exec_r4_test_wait(&bucket->notifier_owner_clear_release))
				environment->protocol_errors++;
			WRITE_ONCE(bucket->hold_notifier_before_owner_clear,
				   false);
		}
		raw_spin_lock(&bucket->layout.membership_lock);
		if (bucket->layout.restart_required ||
		    bucket->layout.target_generation !=
			bucket->layout.pass_generation ||
		    bucket->layout.membership_sequence !=
			bucket->layout.pass_membership_sequence) {
			bucket->layout.pass_generation = 0;
			queue_next = true;
		} else {
			bucket->layout.notifier_owned = 0;
			bucket->layout.pass_generation = 0;
			bucket->layout.next_cpu_cursor = -1;
			refcount_dec(&bucket->layout.refs);
			sched_exec_r4_test_mark_fresh_locked(bucket);
		}
		raw_spin_unlock(&bucket->layout.membership_lock);
	}
	return queue_next;
}

static void sched_exec_r4_notifier_worker(struct work_struct *work)
{
	struct sched_exec_r4_bucket *layout =
		container_of(work, struct sched_exec_r4_bucket, notifier_work);
	struct sched_exec_r4_test_bucket *bucket =
		container_of(layout, struct sched_exec_r4_test_bucket, layout);
	struct sched_exec_r4_test_env *environment = bucket->environment;
	bool queue_next;

	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->notifier_running = true;
	bucket->notifier_invocations++;
	raw_spin_unlock(&bucket->layout.membership_lock);
	if (READ_ONCE(bucket->hold_notifier_entry)) {
		complete(&bucket->notifier_entered);
		if (!sched_exec_r4_test_wait(&bucket->notifier_release))
			environment->protocol_errors++;
		WRITE_ONCE(bucket->hold_notifier_entry, false);
	}

	queue_next = sched_exec_r4_test_notifier_quantum(bucket);
	if (queue_next)
		sched_exec_r4_test_queue_notifier(bucket);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->notifier_running = false;
	raw_spin_unlock(&bucket->layout.membership_lock);
}

static void sched_exec_r4_test_drop_dirty_locked(struct sched_exec_r4_test_projection *projection)
{
	struct sched_exec_r4_test_rq *rq = projection->rq;

	lockdep_assert_held(&rq->lock);
	if (!projection->layout.dirty_owned)
		return;
	list_del_init(&projection->layout.dirty_node);
	projection->layout.dirty_owned = 0;
	rq->layout.dirty_depth--;
	projection->dirty_refs--;
	refcount_dec(&projection->layout.refs);
}

static u32
sched_exec_r4_test_rq_offline_locked(struct sched_exec_r4_test_env *environment,
				     struct sched_exec_r4_test_rq *rq)
{
	u32 i, visits = 0;

	lockdep_assert_held(&rq->lock);
	lockdep_assert_irqs_disabled();
	rq->layout.accepting = 0;
	rq->queue_enabled = false;
	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++) {
		struct sched_exec_r4_test_bucket *bucket =
			environment->buckets[i];
		struct sched_exec_r4_test_projection *projection;

		if (!bucket)
			continue;
		projection = sched_exec_r4_test_lookup(bucket, rq->id);
		if (!projection)
			continue;
		visits++;
		raw_spin_lock(&bucket->layout.membership_lock);
		sched_exec_r4_test_settle_locked(projection);
		sched_exec_r4_test_drop_dirty_locked(projection);
		projection->layout.state = SCHED_EXEC_R4_BUCKET_BLOCKED;
		raw_spin_unlock(&bucket->layout.membership_lock);
	}
	return visits;
}

static void
sched_exec_r4_test_rq_offline_drain(struct sched_exec_r4_test_env *environment,
				    struct sched_exec_r4_test_rq *rq)
{
	unsigned long flags;

	/* The sleepable phase is outside every synthetic scheduler lock. */
	if (irq_work_is_pending(&rq->layout.dispatch_irq_work))
		environment->cancel_irq_pending++;
	irq_work_sync(&rq->layout.dispatch_irq_work);
	if (work_pending(&rq->layout.recovery_work))
		environment->cancel_work_pending++;
	if (atomic_read(&rq->work_running))
		environment->cancel_work_running++;
	cancel_work_sync(&rq->layout.recovery_work);
	raw_spin_lock_irqsave(&rq->lock, flags);
	atomic_set(&rq->work_queues, 0);
	atomic_set(&rq->work_starts, 0);
	atomic_set(&rq->work_running, 0);
	rq->layout.recovery_owned = 0;
	if (!list_empty(&rq->layout.dirty_head) || rq->layout.dirty_depth)
		environment->protocol_errors++;
	raw_spin_unlock_irqrestore(&rq->lock, flags);
}

static int sched_exec_r4_test_rq_offline(struct sched_exec_r4_test_env *environment, u32 id)
{
	struct sched_exec_r4_test_rq *rq;
	unsigned long flags;
	u32 visits;

	if (id >= ARRAY_SIZE(environment->rq) || !environment->rq[id])
		return -ENOENT;
	rq = environment->rq[id];
	raw_spin_lock_irqsave(&rq->lock, flags);
	visits = sched_exec_r4_test_rq_offline_locked(environment, rq);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	sched_exec_r4_test_rq_offline_drain(environment, rq);
	return visits <= SCHED_EXEC_R4_B_MAX ? 0 : -E2BIG;
}

static int
sched_exec_r4_test_observe_current(struct sched_exec_r4_test_rq *rq,
				   u64 token, bool revalidated)
{
	unsigned long flags;

	raw_spin_lock_irqsave(&rq->lock, flags);
	if (rq->observed_request_sequence == rq->request_sequence) {
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		return -EALREADY;
	}
	if (token == rq->current_token && !revalidated) {
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		return -EAGAIN;
	}
	rq->current_token = token;
	rq->observation_sequence++;
	rq->observed_request_sequence = rq->request_sequence;
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	return 0;
}

static int sched_exec_r4_test_registry_publish(struct sched_exec_r4_test_env *environment,
					       struct sched_exec_r4_test_bucket *bucket)
{
	if (rcu_access_pointer(environment->registry))
		return -EBUSY;
	bucket->published = true;
	rcu_assign_pointer(environment->registry, bucket);
	return 0;
}

static void sched_exec_r4_test_rcu_callback(struct rcu_head *head)
{
	struct sched_exec_r4_bucket *layout =
		container_of(head, struct sched_exec_r4_bucket, rcu);
	struct sched_exec_r4_test_bucket *bucket =
		container_of(layout, struct sched_exec_r4_test_bucket, layout);

	bucket->rcu_callback_seen = true;
	bucket->environment->rcu_callbacks++;
	complete(&bucket->rcu_done);
}

static int sched_exec_r4_test_retire(struct sched_exec_r4_test_bucket *bucket)
{
	struct sched_exec_r4_test_env *environment = bucket->environment;
	struct sched_exec_r4_test_projection
		*projection[SCHED_EXEC_R4_TEST_MAX_RQS] = {};
	bool was_published;
	u32 cpu;

	raw_spin_lock(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_R4_BUCKET_RETIRING) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		return -EALREADY;
	}
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_RETIRING;
	bucket->queue_enabled = false;
	was_published = bucket->published;
	if (was_published) {
		rcu_assign_pointer(environment->registry, NULL);
		bucket->published = false;
	}
	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++)
		projection[cpu] = sched_exec_r4_test_lookup(bucket, cpu);
	if (work_pending(&bucket->layout.notifier_work))
		environment->cancel_work_pending++;
	if (bucket->notifier_running)
		environment->cancel_work_running++;
	raw_spin_unlock(&bucket->layout.membership_lock);
	/* Snapshot recovery cancellation state before releasing the test gate. */
	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++) {
		struct sched_exec_r4_test_projection *p = projection[cpu];
		struct sched_exec_r4_test_rq *rq;
		unsigned long flags;

		if (!p)
			continue;
		rq = p->rq;
		raw_spin_lock_irqsave(&rq->lock, flags);
		if (atomic_read(&rq->work_running)) {
			environment->cancel_work_running++;
			if (p->layout.desired_generation !=
			    p->layout.observed_generation)
				environment->cancel_work_requeued++;
		}
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}
	complete(&bucket->retire_blocked);
	if (READ_ONCE(bucket->hold_retire_after_block)) {
		if (!sched_exec_r4_test_wait(&bucket->retire_release))
			environment->protocol_errors++;
		WRITE_ONCE(bucket->hold_retire_after_block, false);
	}

	/* No publisher can acquire new ownership after queue_enabled is clear. */
	cancel_work_sync(&bucket->layout.notifier_work);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->notifier_running = false;
	if (bucket->layout.notifier_owned) {
		bucket->layout.notifier_owned = 0;
		refcount_dec(&bucket->layout.refs);
	}
	raw_spin_unlock(&bucket->layout.membership_lock);

	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++) {
		struct sched_exec_r4_test_projection *p = projection[cpu];
		struct sched_exec_r4_test_rq *rq;
		unsigned long flags;

		if (!p)
			continue;
		rq = p->rq;
		raw_spin_lock_irqsave(&rq->lock, flags);
		raw_spin_lock(&bucket->layout.membership_lock);
		sched_exec_r4_test_settle_locked(p);
		sched_exec_r4_test_drop_dirty_locked(p);
		p->layout.state = SCHED_EXEC_R4_BUCKET_RETIRING;
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}

	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++) {
		struct sched_exec_r4_test_projection *p = projection[cpu];
		struct sched_exec_r4_test_rq *rq;
		unsigned long flags;

		if (!p)
			continue;
		rq = p->rq;
		irq_work_sync(&rq->layout.dispatch_irq_work);
		raw_spin_lock_irqsave(&rq->lock, flags);
		if (list_empty(&rq->layout.dirty_head)) {
			raw_spin_unlock_irqrestore(&rq->lock, flags);
			cancel_work_sync(&rq->layout.recovery_work);
			raw_spin_lock_irqsave(&rq->lock, flags);
			atomic_set(&rq->work_queues, 0);
			atomic_set(&rq->work_starts, 0);
			atomic_set(&rq->work_running, 0);
			rq->layout.recovery_owned = 0;
		}
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		if (refcount_read(&p->layout.refs) != 1)
			environment->protocol_errors++;
		rq->slots--;
		xa_erase(&bucket->layout.projections, rq->id);
		p->prepared = false;
		kfree(p);
	}

	if (!cpumask_empty(bucket->layout.active_rqs) ||
	    !xa_empty(&bucket->layout.projections) ||
	    refcount_read(&bucket->layout.refs) != 1)
		environment->protocol_errors++;
	if (was_published) {
		complete(&bucket->retire_before_grace);
		synchronize_rcu();
		call_rcu(&bucket->layout.rcu,
			 sched_exec_r4_test_rcu_callback);
		if (!sched_exec_r4_test_wait(&bucket->rcu_done)) {
			environment->protocol_errors++;
			rcu_barrier();
		}
		if (!bucket->rcu_callback_seen)
			environment->protocol_errors++;
	}
	if (!refcount_dec_and_test(&bucket->layout.refs))
		environment->protocol_errors++;
	free_cpumask_var(bucket->layout.active_rqs);
	xa_destroy(&bucket->layout.projections);
	environment->buckets[bucket->environment_index] = NULL;
	kfree(bucket);
	return 0;
}

static void sched_exec_r4_test_gate_worker(struct work_struct *work)
{
	struct sched_exec_r4_test_gate_work *gate =
		container_of(work, struct sched_exec_r4_test_gate_work, work);

	complete(&gate->entered);
	sched_exec_r4_test_wait(&gate->release);
	complete(&gate->done);
}

static void sched_exec_r4_test_gate_cancel(void *data)
{
	struct sched_exec_r4_test_gate_work *gate = data;

	complete_all(&gate->release);
	cancel_work_sync(&gate->work);
}

static struct sched_exec_r4_test_gate_work *
sched_exec_r4_test_gate_create(struct kunit *test)
{
	struct sched_exec_r4_test_gate_work *gate;

	gate = kunit_kzalloc(test, sizeof(*gate), GFP_KERNEL);
	if (!gate)
		return NULL;
	INIT_WORK(&gate->work, sched_exec_r4_test_gate_worker);
	init_completion(&gate->entered);
	init_completion(&gate->release);
	init_completion(&gate->done);
	if (kunit_add_action_or_reset(test, sched_exec_r4_test_gate_cancel,
				      gate))
		return NULL;
	return gate;
}

static int sched_exec_r4_test_retire_thread_fn(void *data)
{
	struct sched_exec_r4_test_retire_thread *thread = data;

	thread->result = sched_exec_r4_test_retire(thread->bucket);
	complete(&thread->done);
	return 0;
}

static int sched_exec_r4_test_reader_thread_fn(void *data)
{
	struct sched_exec_r4_test_reader_thread *thread = data;

	rcu_read_lock();
	thread->seen = rcu_dereference(thread->environment->registry);
	complete(&thread->entered);
	while (!atomic_read(&thread->release))
		cpu_relax();
	rcu_read_unlock();
	complete(&thread->done);
	return 0;
}

static struct sched_exec_r4_test_oracle
sched_exec_r4_test_oracle_snapshot(struct sched_exec_r4_test_bucket *bucket,
				   struct sched_exec_r4_test_rq *rq,
	struct sched_exec_r4_test_projection *projection)
{
	struct sched_exec_r4_test_oracle snapshot = {};
	unsigned long flags;

	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	snapshot.bucket_generation = bucket->layout.generation;
	snapshot.membership_sequence = bucket->layout.membership_sequence;
	snapshot.bucket_state = bucket->layout.state;
	snapshot.bucket_refs = refcount_read(&bucket->layout.refs);
	snapshot.rq_slots = rq->slots;
	snapshot.dirty_depth = rq->layout.dirty_depth;
	snapshot.recovery_owned = rq->layout.recovery_owned;
	snapshot.notifier_owned = bucket->layout.notifier_owned;
	snapshot.rq_initialized = rq->layout.initialized;
	snapshot.rq_accepting = rq->layout.accepting;
	snapshot.request_sequence = rq->request_sequence;
	snapshot.observed_request_sequence = rq->observed_request_sequence;
	snapshot.notifier_visits = bucket->notifier_projection_visits;
	if (projection) {
		snapshot.desired_generation =
			projection->layout.desired_generation;
		snapshot.observed_generation =
			projection->layout.observed_generation;
		snapshot.projection_refs =
			refcount_read(&projection->layout.refs);
		snapshot.contributions = projection->layout.contributions;
		snapshot.queued =
			projection->contribution[SCHED_EXEC_R4_TEST_QUEUED];
		snapshot.delayed =
			projection->contribution[SCHED_EXEC_R4_TEST_DELAYED];
		snapshot.current_contributions =
			projection->contribution[SCHED_EXEC_R4_TEST_CURRENT];
		snapshot.active_bit =
			cpumask_test_cpu(rq->id, bucket->layout.active_rqs);
		snapshot.dirty_owned = projection->layout.dirty_owned;
		snapshot.neutral = projection->neutral;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	return snapshot;
}

static void
sched_exec_r4_test_oracle_assert(struct kunit *test,
				 const struct sched_exec_r4_test_oracle *expected,
				 const struct sched_exec_r4_test_oracle *actual)
{
	KUNIT_EXPECT_EQ(test, actual->bucket_generation,
			expected->bucket_generation);
	KUNIT_EXPECT_EQ(test, actual->membership_sequence,
			expected->membership_sequence);
	KUNIT_EXPECT_EQ(test, actual->desired_generation,
			expected->desired_generation);
	KUNIT_EXPECT_EQ(test, actual->observed_generation,
			expected->observed_generation);
	KUNIT_EXPECT_EQ(test, actual->request_sequence,
			expected->request_sequence);
	KUNIT_EXPECT_EQ(test, actual->observed_request_sequence,
			expected->observed_request_sequence);
	KUNIT_EXPECT_EQ(test, actual->bucket_state, expected->bucket_state);
	KUNIT_EXPECT_EQ(test, actual->bucket_refs, expected->bucket_refs);
	KUNIT_EXPECT_EQ(test, actual->projection_refs,
			expected->projection_refs);
	KUNIT_EXPECT_EQ(test, actual->contributions, expected->contributions);
	KUNIT_EXPECT_EQ(test, actual->queued, expected->queued);
	KUNIT_EXPECT_EQ(test, actual->delayed, expected->delayed);
	KUNIT_EXPECT_EQ(test, actual->current_contributions,
			expected->current_contributions);
	KUNIT_EXPECT_EQ(test, actual->rq_slots, expected->rq_slots);
	KUNIT_EXPECT_EQ(test, actual->dirty_depth, expected->dirty_depth);
	KUNIT_EXPECT_EQ(test, actual->notifier_visits,
			expected->notifier_visits);
	KUNIT_EXPECT_EQ(test, actual->active_bit, expected->active_bit);
	KUNIT_EXPECT_EQ(test, actual->dirty_owned, expected->dirty_owned);
	KUNIT_EXPECT_EQ(test, actual->recovery_owned,
			expected->recovery_owned);
	KUNIT_EXPECT_EQ(test, actual->notifier_owned,
			expected->notifier_owned);
	KUNIT_EXPECT_EQ(test, actual->rq_initialized,
			expected->rq_initialized);
	KUNIT_EXPECT_EQ(test, actual->rq_accepting, expected->rq_accepting);
	KUNIT_EXPECT_EQ(test, actual->neutral, expected->neutral);
}

static bool sched_exec_r4_test_idle(struct sched_exec_r4_test_env *environment)
{
	unsigned long flags;
	bool idle;
	u32 i;

	for (i = 0; i < ARRAY_SIZE(environment->rq); i++) {
		struct sched_exec_r4_test_rq *rq = environment->rq[i];

		if (!rq)
			continue;
		if (irq_work_is_pending(&rq->layout.dispatch_irq_work) ||
		    irq_work_is_busy(&rq->layout.dispatch_irq_work) ||
		    sched_exec_r4_test_work_pending(rq) ||
		    atomic_read(&rq->work_running))
			return false;
		raw_spin_lock_irqsave(&rq->lock, flags);
		idle = list_empty(&rq->layout.dirty_head) &&
		       !rq->layout.dirty_depth && !rq->layout.recovery_owned;
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		if (!idle)
			return false;
	}

	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++) {
		struct sched_exec_r4_test_bucket *bucket =
			environment->buckets[i];

		if (!bucket)
			continue;
		raw_spin_lock(&bucket->layout.membership_lock);
		idle = !work_pending(&bucket->layout.notifier_work) &&
		       !bucket->notifier_running &&
		       !bucket->layout.notifier_owned;
		raw_spin_unlock(&bucket->layout.membership_lock);
		if (!idle)
			return false;
	}

	return true;
}

static void sched_exec_r4_test_drain(struct sched_exec_r4_test_env *environment)
{
	u32 i, round;

	/*
	 * Bound two complete B_MAX recovery passes around one notifier restart
	 * over every test rq, plus terminal dispatch and owner-clear rounds.
	 */
	for (round = 0; round < SCHED_EXEC_R4_TEST_DRAIN_ROUNDS; round++) {
		for (i = 0; i < ARRAY_SIZE(environment->rq); i++)
			if (environment->rq[i])
				irq_work_sync(&environment->rq[i]->layout.dispatch_irq_work);
		flush_workqueue(environment->workqueue);
		if (sched_exec_r4_test_idle(environment))
			return;
	}
	environment->protocol_errors++;
}

static int sched_exec_r4_test_setup_one(struct kunit *test,
					struct sched_exec_r4_test_env **environment_result,
	struct sched_exec_r4_test_bucket **bucket_result,
	struct sched_exec_r4_test_rq **rq_result,
	struct sched_exec_r4_test_projection **projection_result)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	if (!environment || ret)
		return ret ?: -ENOMEM;
	ret = sched_exec_r4_test_rq_online(environment, 0);
	if (ret)
		return ret;
	ret = sched_exec_r4_test_bucket_create(environment, 1, &bucket);
	if (ret)
		return ret;
	ret = sched_exec_r4_test_prepare(environment, bucket,
					 environment->rq[0], &projection);
	if (ret)
		return ret;
	*environment_result = environment;
	*bucket_result = bucket;
	*rq_result = environment->rq[0];
	*projection_result = projection;
	return 0;
}

struct sched_exec_r4_test_irq_release {
	struct sched_exec_r4_test_rq *rq;
	struct completion done;
};

struct sched_exec_r4_test_offline_thread {
	struct sched_exec_r4_test_env *environment;
	u32 id;
	struct completion entered;
	struct completion done;
	int result;
};

static int sched_exec_r4_test_irq_release_fn(void *data)
{
	struct sched_exec_r4_test_irq_release *release = data;

	if (sched_exec_r4_test_wait(&release->rq->irq_callback_entered))
		atomic_set(&release->rq->hold_irq_callback, 0);
	complete(&release->done);
	return 0;
}

static struct task_struct *
sched_exec_r4_test_hold_one_irq(struct sched_exec_r4_test_irq_release *release,
				struct sched_exec_r4_test_rq *rq)
{
	reinit_completion(&rq->irq_callback_entered);
	atomic_set(&rq->hold_irq_callback, 1);
	release->rq = rq;
	init_completion(&release->done);
	return kthread_run(sched_exec_r4_test_irq_release_fn, release,
			   "sched_exec_r4_irq_release");
}

static int sched_exec_r4_test_offline_thread_fn(void *data)
{
	struct sched_exec_r4_test_offline_thread *thread = data;

	complete(&thread->entered);
	thread->result = sched_exec_r4_test_rq_offline(thread->environment,
						       thread->id);
	complete(&thread->done);
	return 0;
}

static void
sched_exec_r4_test_expect_clean(struct kunit *test,
				struct sched_exec_r4_test_env *environment)
{
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_r4_test_bmax_0_1_63_64_and_65_reject(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	u32 i;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_online(environment, 0), 0);
	KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 0U);
	for (i = 0; i < SCHED_EXEC_R4_TEST_MAX_BUCKETS; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_bucket_create(environment, i,
								 &bucket),
			0);
		ret = sched_exec_r4_test_prepare(environment, bucket,
						 environment->rq[0],
						 &projection);
		if (i < SCHED_EXEC_R4_B_MAX) {
			KUNIT_EXPECT_EQ(test, ret, 0);
			KUNIT_EXPECT_NOT_NULL(test, projection);
		} else {
			KUNIT_EXPECT_EQ(test, ret, -ENOSPC);
			KUNIT_EXPECT_NULL(test, projection);
		}
		if (i == 0)
			KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 1U);
		if (i == 62)
			KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 63U);
		if (i == 63)
			KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 64U);
	}
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "0,1,63,64,65",
				   "none", 5);
}

static void
sched_exec_r4_test_allocation_fault_every_pre_runnable_site_and_retry(struct kunit *test)
{
	static const enum sched_exec_r4_test_fault_site sites[] = {
		SCHED_EXEC_R4_TEST_FAULT_WORKQUEUE_CREATE,
		SCHED_EXEC_R4_TEST_FAULT_BUCKET_CONTROL,
		SCHED_EXEC_R4_TEST_FAULT_ACTIVE_RQ_CPUMASK,
		SCHED_EXEC_R4_TEST_FAULT_RQ_STATE_SHELL,
		SCHED_EXEC_R4_TEST_FAULT_PROJECTION,
		SCHED_EXEC_R4_TEST_FAULT_XARRAY_RESERVE,
	};
	u32 i;

	for (i = 0; i < ARRAY_SIZE(sites); i++) {
		struct sched_exec_r4_test_env *environment;
		struct sched_exec_r4_test_bucket *bucket = NULL;
		struct sched_exec_r4_test_projection *projection = NULL;
		int ret;

		environment = sched_exec_r4_test_env_create(test, sites[i], &ret);
		KUNIT_ASSERT_NOT_NULL(test, environment);
		if (sites[i] == SCHED_EXEC_R4_TEST_FAULT_WORKQUEUE_CREATE) {
			KUNIT_EXPECT_EQ(test, ret, -ENOMEM);
			KUNIT_EXPECT_NULL(test, environment->workqueue);
			continue;
		}
		KUNIT_ASSERT_EQ(test, ret, 0);
		switch (sites[i]) {
		case SCHED_EXEC_R4_TEST_FAULT_BUCKET_CONTROL:
		case SCHED_EXEC_R4_TEST_FAULT_ACTIVE_RQ_CPUMASK:
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_bucket_create(environment, 1,
									 &bucket),
				-ENOMEM);
			KUNIT_EXPECT_NULL(test, bucket);
			environment->fail_site = SCHED_EXEC_R4_TEST_FAULT_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_bucket_create(environment, 1,
									 &bucket),
				0);
			break;
		case SCHED_EXEC_R4_TEST_FAULT_RQ_STATE_SHELL:
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_rq_online(environment, 0),
				-ENOMEM);
			KUNIT_EXPECT_NULL(test, environment->rq[0]);
			environment->fail_site = SCHED_EXEC_R4_TEST_FAULT_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_rq_online(environment, 0), 0);
			break;
		case SCHED_EXEC_R4_TEST_FAULT_PROJECTION:
		case SCHED_EXEC_R4_TEST_FAULT_XARRAY_RESERVE:
			KUNIT_ASSERT_EQ(test,
					sched_exec_r4_test_rq_online(environment, 0), 0);
			KUNIT_ASSERT_EQ(test,
					sched_exec_r4_test_bucket_create(environment, 1,
									 &bucket),
				0);
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_prepare(environment, bucket,
								   environment->rq[0], &projection),
				-ENOMEM);
			KUNIT_EXPECT_NULL(test, projection);
			KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 0U);
			KUNIT_EXPECT_TRUE(test,
					  xa_empty(&bucket->layout.projections));
			environment->fail_site = SCHED_EXEC_R4_TEST_FAULT_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_r4_test_prepare(environment, bucket,
								   environment->rq[0], &projection),
				0);
			break;
		default:
			KUNIT_FAIL(test, "unexpected fault site %u", sites[i]);
		}
		sched_exec_r4_test_expect_clean(test, environment);
	}
	sched_exec_r4_test_receipt(test, __func__, "inject-fail-clean-retry",
				   "all-six", 12);
}

static void sched_exec_r4_test_duplicate_irq_kick_coalesces(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	struct sched_exec_r4_test_rq *rq;
	unsigned long flags;
	u32 i;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED),
			0);
	for (i = 0; i < SCHED_EXEC_R4_TEST_STRESS_ITERATIONS; i++) {
		raw_spin_lock_irqsave(&rq->lock, flags);
		sched_exec_r4_test_kick_locked(projection);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}
	KUNIT_EXPECT_EQ(test, rq->layout.dirty_depth, 1U);
	KUNIT_EXPECT_EQ(test, projection->dirty_refs, 1U);
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation,
			projection->layout.desired_generation);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "2048 duplicate kicks",
				   "none", 2048);
}

static void
sched_exec_r4_test_publication_pending_case(struct kunit *test,
					    const char *case_name,
					    const char *schedule)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_EXPECT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	irq_work_sync(&rq->layout.dispatch_irq_work);
	KUNIT_EXPECT_TRUE(test, sched_exec_r4_test_work_pending(rq));
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 2ULL);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, case_name, schedule, "none", 3);
}

static void sched_exec_r4_test_publication_while_irq_pending(struct kunit *test)
{
	sched_exec_r4_test_publication_pending_case(test, __func__,
						    "publish-before-irq-dispatch");
}

static void sched_exec_r4_test_publication_while_irq_callback_dispatches(struct kunit *test)
{
	struct sched_exec_r4_test_irq_release release;
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	task = sched_exec_r4_test_hold_one_irq(&release, rq);
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_EXPECT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&release.done));
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_GE(test, rq->irq_callbacks, 1U);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 2ULL);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "hard-irq-checkpoint-publish",
				   "none", 4);
}

static void sched_exec_r4_test_publication_while_work_pending(struct kunit *test)
{
	sched_exec_r4_test_publication_pending_case(test, __func__,
						    "publish-while-work-pending");
}

static void sched_exec_r4_test_publication_while_work_running(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_entered));
	KUNIT_EXPECT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	complete(&rq->recovery_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 2ULL);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "worker-entry-publish-release",
				   "none", 4);
}

static void sched_exec_r4_test_irq_callback_dispatch_only_unconditional_queue(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_GE(test, rq->irq_callbacks, 1U);
	KUNIT_EXPECT_GE(test, rq->recovery_invocations, 1U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "hard-irq-to-unbound-work",
				   "none", 2);
}

static void sched_exec_r4_test_queue_work_false_pending_owner_retained(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	irq_work_sync(&rq->layout.dispatch_irq_work);
	sched_exec_r4_dispatch_irq(&rq->layout.dispatch_irq_work);
	KUNIT_EXPECT_GE(test, environment->work_queue_false_pending, 1U);
	KUNIT_EXPECT_TRUE(test, rq->layout.recovery_owned);
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "duplicate-dispatch-pending",
				   "none", 3);
}

static void sched_exec_r4_test_queue_work_false_running_owner_retained(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_entered));
	sched_exec_r4_dispatch_irq(&rq->layout.dispatch_irq_work);
	sched_exec_r4_dispatch_irq(&rq->layout.dispatch_irq_work);
	KUNIT_EXPECT_TRUE(test, rq->layout.recovery_owned);
	KUNIT_EXPECT_GE(test, environment->work_queue_false_pending +
				 environment->work_queue_false_running, 1U);
	complete(&rq->recovery_release);
	sched_exec_r4_test_drain(environment);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "duplicate-dispatch-running",
				   "none", 3);
}

static void
sched_exec_r4_test_recovery_reinsert_case(struct kunit *test,
					  const char *case_name,
					  const char *schedule)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	unsigned long flags;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_final = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_final));
	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	projection->layout.desired_generation++;
	sched_exec_r4_test_kick_locked(projection);
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	complete(&rq->recovery_final_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation,
			projection->layout.desired_generation);
	KUNIT_EXPECT_GE(test, rq->recovery_invocations, 2U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, case_name, schedule, "none", 4);
}

static void sched_exec_r4_test_worker_final_empty_vs_insert(struct kunit *test)
{
	sched_exec_r4_test_recovery_reinsert_case(test, __func__,
						  "final-empty-insert-kick");
}

static void sched_exec_r4_test_worker_self_requeue_newest_generation(struct kunit *test)
{
	sched_exec_r4_test_recovery_reinsert_case(test, __func__,
						  "worker-self-requeue-newest");
}

static void sched_exec_r4_test_two_buckets_one_rq_one_projection_quantum(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket[2];
	struct sched_exec_r4_test_projection *projection[2];
	u32 i;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_online(environment, 0), 0);
	for (i = 0; i < ARRAY_SIZE(bucket); i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_bucket_create(environment, i,
								 &bucket[i]), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_prepare(environment, bucket[i],
							   environment->rq[0], &projection[i]), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_add(projection[i],
						       SCHED_EXEC_R4_TEST_QUEUED), 0);
	}
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_GE(test, environment->rq[0]->recovery_invocations, 2U);
	KUNIT_EXPECT_EQ(test, projection[0]->layout.observed_generation,
			projection[0]->layout.desired_generation);
	KUNIT_EXPECT_EQ(test, projection[1]->layout.observed_generation,
			projection[1]->layout.desired_generation);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "two-dirty-one-per-invocation",
				   "none", 4);
}

static void sched_exec_r4_test_dirty_node_unique_and_bounded(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	u32 i, count = 0;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_online(environment, 0), 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	for (i = 0; i < SCHED_EXEC_R4_B_MAX; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_bucket_create(environment, i,
								 &bucket), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_prepare(environment, bucket,
							   environment->rq[0], &projection), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_add(projection,
						       SCHED_EXEC_R4_TEST_QUEUED), 0);
	}
	list_for_each_entry(projection, &environment->rq[0]->layout.dirty_head,
			    layout.dirty_node)
		count++;
	KUNIT_EXPECT_EQ(test, count, SCHED_EXEC_R4_B_MAX);
	KUNIT_EXPECT_EQ(test, environment->rq[0]->layout.dirty_depth,
			SCHED_EXEC_R4_B_MAX);
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_TRUE(test,
			  list_empty(&environment->rq[0]->layout.dirty_head));
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "64-unique-preallocated-nodes",
				   "none", 64);
}

static void
sched_exec_r4_test_notifier_old_partial_final_republish_restart_bound(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_after_reference = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_after_reference));
	for (ret = 0; ret < SCHED_EXEC_R4_TEST_STRESS_ITERATIONS; ret++)
		KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	complete(&bucket->notifier_reference_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_LE(test, bucket->notifier_projection_visits, 2U);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation,
			bucket->layout.generation);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__,
				   "old-pass-then-2048-republish-newest-pass",
				   "none", 2048);
}

static void sched_exec_r4_test_notifier_generation_change_at_owner_clear(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_before_owner_clear = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_before_owner_clear));
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	complete(&bucket->notifier_owner_clear_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_FALSE(test, bucket->layout.notifier_owned);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 3ULL);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "publish-at-owner-clear",
				   "none", 4);
}

static int
sched_exec_r4_test_setup_two_rqs(struct kunit *test,
				 struct sched_exec_r4_test_env **environment_result,
	struct sched_exec_r4_test_bucket **bucket_result,
	struct sched_exec_r4_test_projection **first_result,
	struct sched_exec_r4_test_projection **second_result)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *first, *second;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	if (!environment || ret)
		return ret ?: -ENOMEM;
	if (sched_exec_r4_test_rq_online(environment, 0) ||
	    sched_exec_r4_test_rq_online(environment, 1))
		return -ENOMEM;
	ret = sched_exec_r4_test_bucket_create(environment, 1, &bucket);
	if (ret)
		return ret;
	ret = sched_exec_r4_test_prepare(environment, bucket,
					 environment->rq[0], &first);
	if (ret)
		return ret;
	ret = sched_exec_r4_test_prepare(environment, bucket,
					 environment->rq[1], &second);
	if (ret)
		return ret;
	*environment_result = environment;
	*bucket_result = bucket;
	*first_result = first;
	*second_result = second;
	return 0;
}

static void
sched_exec_r4_test_membership_owner_clear_case(struct kunit *test,
					       const char *case_name,
					       bool assert_late_fresh)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *first, *second;
	int ret;

	ret = sched_exec_r4_test_setup_two_rqs(test, &environment, &bucket,
					       &first, &second);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(first, SCHED_EXEC_R4_TEST_QUEUED),
			0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_before_owner_clear = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_before_owner_clear));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(second, SCHED_EXEC_R4_TEST_QUEUED),
			0);
	complete(&bucket->notifier_owner_clear_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, second->layout.observed_generation,
			bucket->layout.generation);
	if (assert_late_fresh)
		KUNIT_EXPECT_EQ(test, second->layout.state,
				SCHED_EXEC_R4_BUCKET_FRESH);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, case_name,
				   "late-member-at-owner-clear-self-kick",
				   "none", 5);
}

static void sched_exec_r4_test_notifier_membership_change_at_owner_clear(struct kunit *test)
{
	sched_exec_r4_test_membership_owner_clear_case(test, __func__, false);
}

static void sched_exec_r4_test_late_admission_after_cursor_self_kicks(struct kunit *test)
{
	sched_exec_r4_test_membership_owner_clear_case(test, __func__, true);
}

static void sched_exec_r4_test_member_remove_before_cursor(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *first, *second;
	int ret;

	ret = sched_exec_r4_test_setup_two_rqs(test, &environment, &bucket,
					       &first, &second);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(first, SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(second, SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_entry = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_remove(second, SCHED_EXEC_R4_TEST_QUEUED),
			0);
	complete(&bucket->notifier_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_TRUE(test, second->neutral);
	KUNIT_EXPECT_FALSE(test,
			   cpumask_test_cpu(1, bucket->layout.active_rqs));
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "remove-before-cursor",
				   "none", 4);
}

static void sched_exec_r4_test_member_remove_after_reference_before_rq_lock(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_after_reference = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_after_reference));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_remove(projection,
						  SCHED_EXEC_R4_TEST_QUEUED), 0);
	complete(&bucket->notifier_reference_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_TRUE(test, projection->neutral);
	KUNIT_EXPECT_EQ(test, projection->notifier_refs, 0U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "ref-remove-revalidate",
				   "none", 4);
}

static void sched_exec_r4_test_queued_delayed_current_accounting(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	struct sched_exec_r4_test_oracle actual;
	const struct sched_exec_r4_test_oracle expected = {
		.bucket_generation = 1,
		.membership_sequence = 1,
		.desired_generation = 1,
		.bucket_state = SCHED_EXEC_R4_BUCKET_STALE,
		.bucket_refs = 4,
		.projection_refs = 8,
		.contributions = 3,
		.queued = 1,
		.delayed = 1,
		.current_contributions = 1,
		.rq_slots = 1,
		.dirty_depth = 1,
		.active_bit = true,
		.dirty_owned = true,
		.recovery_owned = true,
		.rq_initialized = true,
		.rq_accepting = true,
	};
	struct sched_exec_r4_test_rq *rq;
	u32 class;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	for (class = 0; class < SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS;
	     class++)
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_add(projection, class), 0);
	actual = sched_exec_r4_test_oracle_snapshot(bucket, rq, projection);
	sched_exec_r4_test_oracle_assert(test, &expected, &actual);
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	for (class = 0; class < SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS;
	     class++)
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_remove(projection, class), 0);
	KUNIT_EXPECT_TRUE(test, projection->neutral);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "queued-delayed-current",
				   "none", 6);
}

static void
sched_exec_r4_test_current_observation_case(struct kunit *test,
					    const char *case_name,
					    bool revalidated)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	u64 token;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_CURRENT), 0);
	sched_exec_r4_test_drain(environment);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_GT(test, rq->request_sequence,
			rq->observed_request_sequence);
	token = revalidated ? rq->current_token : rq->current_token + 1;
	KUNIT_EXPECT_EQ(test,
			sched_exec_r4_test_observe_current(rq, token, revalidated),
			0);
	KUNIT_EXPECT_EQ(test, rq->observed_request_sequence,
			rq->request_sequence);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, case_name,
				   revalidated ? "request-then-revalidate":
			      "request-then-token-change",
		"none", 4);
}

static void sched_exec_r4_test_current_request_then_changed_observation(struct kunit *test)
{
	sched_exec_r4_test_current_observation_case(test, __func__, false);
}

static void sched_exec_r4_test_current_request_then_revalidated_observation(struct kunit *test)
{
	sched_exec_r4_test_current_observation_case(test, __func__, true);
}

static void sched_exec_r4_test_migration_success_remove_neutral_add(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *first, *second;
	struct sched_exec_r4_test_gate_work *gate;
	u32 i;
	int ret;

	ret = sched_exec_r4_test_setup_two_rqs(test, &environment, &bucket,
					       &first, &second);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	for (i = 0; i < SCHED_EXEC_R4_TEST_STRESS_ITERATIONS; i++) {
		struct sched_exec_r4_test_projection *from = i & 1 ? second : first;
		struct sched_exec_r4_test_projection *to = i & 1 ? first : second;

		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_add(from, SCHED_EXEC_R4_TEST_QUEUED),
			0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_remove(from,
							  SCHED_EXEC_R4_TEST_QUEUED), 0);
		KUNIT_EXPECT_TRUE(test, from->neutral);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_add(to, SCHED_EXEC_R4_TEST_QUEUED), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_remove(to,
							  SCHED_EXEC_R4_TEST_QUEUED), 0);
	}
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_TRUE(test, first->neutral);
	KUNIT_EXPECT_TRUE(test, second->neutral);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__,
				   "2048-remove-neutral-add-migrations",
				   "none", 2048);
}

static void
sched_exec_r4_test_migration_destination_capacity_failure_stays_neutral(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *source_bucket, *bucket;
	struct sched_exec_r4_test_projection *source, *projection;
	u32 i;
	int ret;

	environment = sched_exec_r4_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_online(environment, 0), 0);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_online(environment, 1), 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_bucket_create(environment, 0,
							 &source_bucket), 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_prepare(environment, source_bucket,
						   environment->rq[0], &source), 0);
	for (i = 1; i <= SCHED_EXEC_R4_B_MAX; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_bucket_create(environment, i,
								 &bucket), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_prepare(environment, bucket,
							   environment->rq[1], &projection), 0);
	}
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(source, SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_remove(source,
						  SCHED_EXEC_R4_TEST_QUEUED), 0);
	ret = sched_exec_r4_test_prepare(environment, source_bucket,
					 environment->rq[1], &projection);
	KUNIT_EXPECT_EQ(test, ret, -ENOSPC);
	KUNIT_EXPECT_NULL(test, projection);
	KUNIT_EXPECT_TRUE(test, source->neutral);
	KUNIT_EXPECT_FALSE(test,
			   cpumask_test_cpu(0, source_bucket->layout.active_rqs));
	sched_exec_r4_test_drain(environment);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "remove-neutral-reject-65",
				   "capacity", 4);
}

static void
sched_exec_r4_test_offline_pending_case(struct kunit *test,
					const char *case_name,
					const char *schedule)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_gate_work *gate;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	irq_work_sync(&rq->layout.dispatch_irq_work);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_offline(environment, 0), 0);
	KUNIT_EXPECT_FALSE(test, rq->layout.accepting);
	KUNIT_EXPECT_EQ(test, rq->layout.dirty_depth, 0U);
	complete(&gate->release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&gate->done));
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, case_name, schedule, "none", 4);
}

static void sched_exec_r4_test_offline_while_irq_pending(struct kunit *test)
{
	sched_exec_r4_test_offline_pending_case(test, __func__,
						"offline-irq-pending");
}

static void sched_exec_r4_test_offline_while_irq_callback_dispatches(struct kunit *test)
{
	struct sched_exec_r4_test_irq_release release;
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	task = sched_exec_r4_test_hold_one_irq(&release, rq);
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&release.done));
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_offline(environment, 0), 0);
	KUNIT_EXPECT_GE(test, rq->irq_callbacks, 1U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "offline-at-hard-irq-checkpoint",
				   "none", 4);
}

static void sched_exec_r4_test_offline_while_work_pending(struct kunit *test)
{
	sched_exec_r4_test_offline_pending_case(test, __func__,
						"offline-work-pending");
}

static void sched_exec_r4_test_offline_while_work_running(struct kunit *test)
{
	struct sched_exec_r4_test_offline_thread thread = {};
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_entered));
	thread.environment = environment;
	init_completion(&thread.entered);
	init_completion(&thread.done);
	task = kthread_run(sched_exec_r4_test_offline_thread_fn, &thread,
			   "sched_exec_r4_offline");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&thread.entered));
	complete(&rq->recovery_release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&thread.done));
	KUNIT_EXPECT_EQ(test, thread.result, 0);
	KUNIT_EXPECT_GE(test, environment->cancel_work_running, 1U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "offline-cancel-running-worker",
				   "none", 5);
}

static void sched_exec_r4_test_offline_while_worker_self_requeues(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	unsigned long flags;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_final = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_final));
	raw_spin_lock_irqsave(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	projection->layout.desired_generation++;
	sched_exec_r4_test_kick_locked(projection);
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	/* Force the callback-vs-running-worker coalescing window to close first. */
	irq_work_sync(&rq->layout.dispatch_irq_work);
	complete(&rq->recovery_final_release);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, rq->layout.dirty_depth, 0U);
	KUNIT_EXPECT_GE(test, rq->recovery_invocations, 2U);
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_rq_offline(environment, 0), 0);
	KUNIT_EXPECT_EQ(test, rq->layout.dirty_depth, 0U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__,
				   "irq-callback-complete-before-worker-self-requeue-offline",
				   "none", 7);
}

static void sched_exec_r4_test_online_initializes_before_accepting(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	u32 i;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (i = 0; i < SCHED_EXEC_R4_TEST_STRESS_ITERATIONS; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_rq_offline(environment, 0), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_rq_online(environment, 0), 0);
		KUNIT_EXPECT_TRUE(test, rq->layout.initialized);
		/* Acquire the final online publication before inspecting state. */
		KUNIT_EXPECT_TRUE(test, smp_load_acquire(&rq->layout.accepting));
		KUNIT_EXPECT_TRUE(test, rq->queue_enabled);
	}
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "2048-offline-online-cycles",
				   "none", 2048);
}

static void sched_exec_r4_test_retire_vs_publisher_and_owner_clear(struct kunit *test)
{
	struct sched_exec_r4_test_retire_thread retire = {};
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket, *stress_bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *task;
	u32 i;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (i = 0; i < SCHED_EXEC_R4_TEST_STRESS_ITERATIONS; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_bucket_create(environment, i + 100,
								 &stress_bucket), 0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_r4_test_retire(stress_bucket), 0);
	}
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	bucket->hold_notifier_before_owner_clear = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_before_owner_clear));
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	complete(&bucket->notifier_owner_clear_release);
	sched_exec_r4_test_drain(environment);
	bucket->hold_retire_after_block = true;
	retire.bucket = bucket;
	init_completion(&retire.done);
	task = kthread_run(sched_exec_r4_test_retire_thread_fn, &retire,
			   "sched_exec_r4_retire_publish");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->retire_blocked));
	KUNIT_EXPECT_EQ(test, sched_exec_r4_test_publish(bucket), -ESHUTDOWN);
	complete(&bucket->retire_release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&retire.done));
	KUNIT_EXPECT_EQ(test, retire.result, 0);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__,
				   "2048-retire-stress-then-publisher-race",
				   "none", 2048);
}

static void
sched_exec_r4_test_retire_vs_notifier_picker_worker_and_rcu_reader(struct kunit *test)
{
	struct sched_exec_r4_test_reader_thread reader = {};
	struct sched_exec_r4_test_retire_thread retire = {};
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *reader_task, *retire_task;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_registry_publish(environment, bucket), 0);
	bucket->hold_notifier_after_reference = true;
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->notifier_after_reference));
	reader.environment = environment;
	init_completion(&reader.entered);
	init_completion(&reader.done);
	atomic_set(&reader.release, 0);
	reader_task = kthread_run(sched_exec_r4_test_reader_thread_fn, &reader,
				  "sched_exec_r4_reader");
	KUNIT_ASSERT_FALSE(test, IS_ERR(reader_task));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&reader.entered));
	KUNIT_EXPECT_PTR_EQ(test, reader.seen, bucket);
	retire.bucket = bucket;
	init_completion(&retire.done);
	retire_task = kthread_run(sched_exec_r4_test_retire_thread_fn, &retire,
				  "sched_exec_r4_retire_rcu");
	KUNIT_ASSERT_FALSE(test, IS_ERR(retire_task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->retire_blocked));
	complete(&bucket->notifier_reference_release);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->retire_before_grace));
	KUNIT_EXPECT_FALSE(test, try_wait_for_completion(&retire.done));
	atomic_set(&reader.release, 1);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&reader.done));
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&retire.done));
	KUNIT_EXPECT_EQ(test, retire.result, 0);
	KUNIT_EXPECT_EQ(test, environment->rcu_callbacks, 1U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__,
				   "notifier-ref-worker-rcu-reader-retire",
				   "none", 7);
}

static void sched_exec_r4_test_cancel_pending_running_and_requeued(struct kunit *test)
{
	struct sched_exec_r4_test_retire_thread retire = {};
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	rq->hold_recovery_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&rq->recovery_entered));
	KUNIT_ASSERT_EQ(test, sched_exec_r4_test_publish(bucket), 0);
	retire.bucket = bucket;
	init_completion(&retire.done);
	task = kthread_run(sched_exec_r4_test_retire_thread_fn, &retire,
			   "sched_exec_r4_cancel_states");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_r4_test_wait(&bucket->retire_blocked));
	complete(&rq->recovery_release);
	KUNIT_ASSERT_TRUE(test, sched_exec_r4_test_wait(&retire.done));
	KUNIT_EXPECT_EQ(test, retire.result, 0);
	KUNIT_EXPECT_GE(test, environment->cancel_work_pending, 1U);
	KUNIT_EXPECT_GE(test, environment->cancel_work_running, 1U);
	KUNIT_EXPECT_GE(test, environment->cancel_work_requeued, 1U);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "cancel-pending-running-requeued",
				   "none", 6);
}

static void sched_exec_r4_test_generation_saturation_blocks_without_wrap(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->layout.generation = U64_MAX - 1;
	raw_spin_unlock(&bucket->layout.membership_lock);
	KUNIT_EXPECT_EQ(test, sched_exec_r4_test_publish(bucket), -EOVERFLOW);
	KUNIT_EXPECT_EQ(test, bucket->layout.generation, U64_MAX);
	KUNIT_EXPECT_EQ(test, bucket->layout.state,
			SCHED_EXEC_R4_BUCKET_BLOCKED);
	KUNIT_EXPECT_FALSE(test, bucket->queue_enabled);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "u64-max-block-no-wrap",
				   "none", 3);
}

static void sched_exec_r4_test_reference_equation_and_cleanup_after_each_failure(struct kunit *test)
{
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_bucket *bucket;
	struct sched_exec_r4_test_projection *projection;
	struct sched_exec_r4_test_rq *rq;
	int ret;

	ret = sched_exec_r4_test_setup_one(test, &environment, &bucket, &rq,
					   &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_add(projection,
					       SCHED_EXEC_R4_TEST_QUEUED), 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_r4_test_remove(projection,
						  SCHED_EXEC_R4_TEST_QUEUED), 0);
	sched_exec_r4_test_drain(environment);
	KUNIT_EXPECT_EQ(test, refcount_read(&bucket->layout.refs), 1U);
	KUNIT_EXPECT_EQ(test, refcount_read(&projection->layout.refs), 1U);
	KUNIT_EXPECT_EQ(test, projection->task_refs, 0U);
	KUNIT_EXPECT_EQ(test, projection->contribution_refs, 0U);
	KUNIT_EXPECT_EQ(test, projection->dirty_refs, 0U);
	KUNIT_EXPECT_EQ(test, projection->notifier_refs, 0U);
	KUNIT_EXPECT_EQ(test, projection->callback_refs, 0U);
	KUNIT_EXPECT_EQ(test, rq->layout.dirty_depth, 0U);
	KUNIT_EXPECT_FALSE(test, rq->layout.recovery_owned);
	sched_exec_r4_test_expect_clean(test, environment);
	sched_exec_r4_test_receipt(test, __func__, "assert-fail-cleanup-equation",
				   "all-six", 9);
}

static struct kunit_case sched_exec_r4_test_cases[] = {
	KUNIT_CASE(sched_exec_r4_test_bmax_0_1_63_64_and_65_reject),
	KUNIT_CASE(sched_exec_r4_test_allocation_fault_every_pre_runnable_site_and_retry),
	KUNIT_CASE(sched_exec_r4_test_duplicate_irq_kick_coalesces),
	KUNIT_CASE(sched_exec_r4_test_publication_while_irq_pending),
	KUNIT_CASE(sched_exec_r4_test_publication_while_irq_callback_dispatches),
	KUNIT_CASE(sched_exec_r4_test_publication_while_work_pending),
	KUNIT_CASE(sched_exec_r4_test_publication_while_work_running),
	KUNIT_CASE(sched_exec_r4_test_irq_callback_dispatch_only_unconditional_queue),
	KUNIT_CASE(sched_exec_r4_test_queue_work_false_pending_owner_retained),
	KUNIT_CASE(sched_exec_r4_test_queue_work_false_running_owner_retained),
	KUNIT_CASE(sched_exec_r4_test_worker_final_empty_vs_insert),
	KUNIT_CASE(sched_exec_r4_test_worker_self_requeue_newest_generation),
	KUNIT_CASE(sched_exec_r4_test_two_buckets_one_rq_one_projection_quantum),
	KUNIT_CASE(sched_exec_r4_test_dirty_node_unique_and_bounded),
	KUNIT_CASE(sched_exec_r4_test_notifier_old_partial_final_republish_restart_bound),
	KUNIT_CASE(sched_exec_r4_test_notifier_generation_change_at_owner_clear),
	KUNIT_CASE(sched_exec_r4_test_notifier_membership_change_at_owner_clear),
	KUNIT_CASE(sched_exec_r4_test_late_admission_after_cursor_self_kicks),
	KUNIT_CASE(sched_exec_r4_test_member_remove_before_cursor),
	KUNIT_CASE(sched_exec_r4_test_member_remove_after_reference_before_rq_lock),
	KUNIT_CASE(sched_exec_r4_test_queued_delayed_current_accounting),
	KUNIT_CASE(sched_exec_r4_test_current_request_then_changed_observation),
	KUNIT_CASE(sched_exec_r4_test_current_request_then_revalidated_observation),
	KUNIT_CASE(sched_exec_r4_test_migration_success_remove_neutral_add),
	KUNIT_CASE(sched_exec_r4_test_migration_destination_capacity_failure_stays_neutral),
	KUNIT_CASE(sched_exec_r4_test_offline_while_irq_pending),
	KUNIT_CASE(sched_exec_r4_test_offline_while_irq_callback_dispatches),
	KUNIT_CASE(sched_exec_r4_test_offline_while_work_pending),
	KUNIT_CASE(sched_exec_r4_test_offline_while_work_running),
	KUNIT_CASE(sched_exec_r4_test_offline_while_worker_self_requeues),
	KUNIT_CASE(sched_exec_r4_test_online_initializes_before_accepting),
	KUNIT_CASE(sched_exec_r4_test_retire_vs_publisher_and_owner_clear),
	KUNIT_CASE(sched_exec_r4_test_retire_vs_notifier_picker_worker_and_rcu_reader),
	KUNIT_CASE(sched_exec_r4_test_cancel_pending_running_and_requeued),
	KUNIT_CASE(sched_exec_r4_test_generation_saturation_blocks_without_wrap),
	KUNIT_CASE(sched_exec_r4_test_reference_equation_and_cleanup_after_each_failure),
	{}
};

static struct kunit_suite sched_exec_r4_test_suite = {
	.name = "sched_exec_lease_r4_concurrency",
	.test_cases = sched_exec_r4_test_cases,
};

kunit_test_suites(&sched_exec_r4_test_suite);

#ifdef CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST

#define SCHED_EXEC_R4_MEASURE_WARMUP_PAIRS	256
#define SCHED_EXEC_R4_MEASURE_PAIRS		10000
#define SCHED_EXEC_R4_MEASURE_BASE_SLICE_NS	700000ULL
#define SCHED_EXEC_R4_MEASURE_ASYNC_P99_NS	10000000ULL
#define SCHED_EXEC_R4_MEASURE_ASYNC_MAX_NS	100000000ULL
#define SCHED_EXEC_R4_MEASURE_AXES_LEN		192

enum sched_exec_r4_measure_gate {
	SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
	SCHED_EXEC_R4_MEASURE_OFFLINE_GATE,
};

struct sched_exec_r4_measure_stats {
	u64 minimum;
	u64 p50;
	u64 p95;
	u64 p99;
	u64 p999;
	u64 maximum;
};

struct sched_exec_r4_measure_arrays {
	u64 *control;
	u64 *treatment;
	u64 *additional;
	u64 *asynchronous;
};

struct sched_exec_r4_measure_sample {
	u64 elapsed_ns;
	u64 asynchronous_ns;
	u32 logical_operations;
	u32 preempt_depth;
	int cpu;
	bool irqs_disabled;
	bool cpu_migration;
	bool clock_error;
};

struct sched_exec_r4_measure_cell;

struct sched_exec_r4_measure_cell {
	const char *family;
	char axes[SCHED_EXEC_R4_MEASURE_AXES_LEN];
	void *fixture;
	int (*prepare)(struct sched_exec_r4_measure_cell *cell,
		       bool treatment);
	struct sched_exec_r4_measure_sample
	(*sample)(struct sched_exec_r4_measure_cell *cell, bool treatment);
	enum sched_exec_r4_measure_gate gate;
	u32 expected_operations;
	bool asynchronous_required;
	bool state_initialized;
	bool control_irqs_disabled;
	bool treatment_irqs_disabled;
	u32 control_preempt_depth;
	u32 treatment_preempt_depth;
	int measurement_cpu;
	u32 cpu_migrations;
	u32 state_errors;
	u32 harness_errors;
};

static void sched_exec_r4_measure_kvfree(void *data)
{
	kvfree(data);
}

static u64 *sched_exec_r4_measure_alloc_samples(struct kunit *test)
{
	u64 *samples;

	samples = kvmalloc_array(SCHED_EXEC_R4_MEASURE_PAIRS,
				 sizeof(*samples), GFP_KERNEL);
	if (!samples)
		return NULL;
	if (kunit_add_action_or_reset(test, sched_exec_r4_measure_kvfree,
				      samples))
		return NULL;
	return samples;
}

static int
sched_exec_r4_measure_arrays_init(struct kunit *test,
				  struct sched_exec_r4_measure_arrays *arrays)
{
	arrays->control = sched_exec_r4_measure_alloc_samples(test);
	arrays->treatment = sched_exec_r4_measure_alloc_samples(test);
	arrays->additional = sched_exec_r4_measure_alloc_samples(test);
	arrays->asynchronous = sched_exec_r4_measure_alloc_samples(test);
	return arrays->control && arrays->treatment && arrays->additional &&
		arrays->asynchronous ? 0 : -ENOMEM;
}

static int sched_exec_r4_measure_u64_cmp(const void *left,
					 const void *right)
{
	const u64 *a = left;
	const u64 *b = right;

	return *a < *b ? -1 : *a > *b;
}

static u64 sched_exec_r4_measure_nearest_rank(const u64 *samples,
					      unsigned int numerator,
					      unsigned int denominator)
{
	unsigned int rank;

	rank = DIV_ROUND_UP(SCHED_EXEC_R4_MEASURE_PAIRS * numerator,
			    denominator);
	return samples[rank - 1];
}

static struct sched_exec_r4_measure_stats
sched_exec_r4_measure_collect(u64 *samples)
{
	struct sched_exec_r4_measure_stats stats;

	sort(samples, SCHED_EXEC_R4_MEASURE_PAIRS, sizeof(*samples),
	     sched_exec_r4_measure_u64_cmp, NULL);
	stats.minimum = samples[0];
	stats.p50 = sched_exec_r4_measure_nearest_rank(samples, 50, 100);
	stats.p95 = sched_exec_r4_measure_nearest_rank(samples, 95, 100);
	stats.p99 = sched_exec_r4_measure_nearest_rank(samples, 99, 100);
	stats.p999 = sched_exec_r4_measure_nearest_rank(samples, 999, 1000);
	stats.maximum = samples[SCHED_EXEC_R4_MEASURE_PAIRS - 1];
	return stats;
}

static void
sched_exec_r4_measure_additional(struct sched_exec_r4_measure_arrays *arrays)
{
	unsigned int i;

	for (i = 0; i < SCHED_EXEC_R4_MEASURE_PAIRS; i++)
		arrays->additional[i] =
			arrays->treatment[i] > arrays->control[i] ?
			arrays->treatment[i] - arrays->control[i] : 0;
}

static bool
sched_exec_r4_measure_local_rejected(const struct sched_exec_r4_measure_stats *additional,
				     enum sched_exec_r4_measure_gate gate)
{
	u64 p99_limit = gate == SCHED_EXEC_R4_MEASURE_OFFLINE_GATE ?
		25000 : 5000;
	u64 p999_limit = gate == SCHED_EXEC_R4_MEASURE_OFFLINE_GATE ?
		40000 : 25000;

	return additional->p99 > p99_limit ||
		additional->p999 > p999_limit ||
		additional->maximum > 50000 ||
		additional->maximum >= SCHED_EXEC_R4_MEASURE_BASE_SLICE_NS;
}

static bool
sched_exec_r4_measure_async_rejected(const struct sched_exec_r4_measure_stats *asynchronous)
{
	return asynchronous->p99 > SCHED_EXEC_R4_MEASURE_ASYNC_P99_NS ||
		asynchronous->maximum > SCHED_EXEC_R4_MEASURE_ASYNC_MAX_NS;
}

static void
sched_exec_r4_measure_pair(struct sched_exec_r4_measure_cell *cell,
			   unsigned int index,
			   struct sched_exec_r4_measure_arrays *arrays,
			   bool record)
{
	struct sched_exec_r4_measure_sample control = {};
	struct sched_exec_r4_measure_sample treatment = {};
	int ret;

	if (index & 1) {
		ret = cell->prepare(cell, true);
		if (!ret)
			treatment = cell->sample(cell, true);
		else
			cell->harness_errors++;
		ret = cell->prepare(cell, false);
		if (!ret)
			control = cell->sample(cell, false);
		else
			cell->harness_errors++;
	} else {
		ret = cell->prepare(cell, false);
		if (!ret)
			control = cell->sample(cell, false);
		else
			cell->harness_errors++;
		ret = cell->prepare(cell, true);
		if (!ret)
			treatment = cell->sample(cell, true);
		else
			cell->harness_errors++;
	}
	if (control.clock_error || treatment.clock_error ||
	    control.cpu_migration || treatment.cpu_migration ||
	    control.logical_operations ||
	    treatment.logical_operations != cell->expected_operations ||
	    (cell->asynchronous_required && !treatment.asynchronous_ns))
		cell->harness_errors++;
	if (control.cpu_migration || treatment.cpu_migration)
		cell->cpu_migrations++;
	if (!cell->state_initialized) {
		cell->control_irqs_disabled = control.irqs_disabled;
		cell->treatment_irqs_disabled = treatment.irqs_disabled;
		cell->control_preempt_depth = control.preempt_depth;
		cell->treatment_preempt_depth = treatment.preempt_depth;
		cell->state_initialized = true;
	} else if (cell->control_irqs_disabled != control.irqs_disabled ||
		   cell->treatment_irqs_disabled != treatment.irqs_disabled ||
		   cell->control_preempt_depth != control.preempt_depth ||
		   cell->treatment_preempt_depth != treatment.preempt_depth) {
		cell->state_errors++;
		cell->harness_errors++;
	}
	if (!record)
		return;
	arrays->control[index] = control.elapsed_ns;
	arrays->treatment[index] = treatment.elapsed_ns;
	arrays->asynchronous[index] = treatment.asynchronous_ns;
}

static bool
sched_exec_r4_measure_run(struct kunit *test,
			  struct sched_exec_r4_measure_cell *cell,
			  struct sched_exec_r4_measure_arrays *arrays)
{
	struct sched_exec_r4_measure_stats control;
	struct sched_exec_r4_measure_stats treatment;
	struct sched_exec_r4_measure_stats additional;
	struct sched_exec_r4_measure_stats asynchronous;
	bool local_rejected, async_rejected;
	unsigned int i;

	cell->harness_errors = 0;
	cell->state_initialized = false;
	cell->cpu_migrations = 0;
	cell->state_errors = 0;
	migrate_disable();
	cell->measurement_cpu = smp_processor_id();
	for (i = 0; i < SCHED_EXEC_R4_MEASURE_WARMUP_PAIRS; i++)
		sched_exec_r4_measure_pair(cell, i, arrays, false);
	for (i = 0; i < SCHED_EXEC_R4_MEASURE_PAIRS; i++) {
		sched_exec_r4_measure_pair(cell, i, arrays, true);
		if (!(i & 255))
			cond_resched();
	}
	if (smp_processor_id() != cell->measurement_cpu) {
		cell->cpu_migrations++;
		cell->harness_errors++;
	}
	migrate_enable();
	sched_exec_r4_measure_additional(arrays);
	control = sched_exec_r4_measure_collect(arrays->control);
	treatment = sched_exec_r4_measure_collect(arrays->treatment);
	additional = sched_exec_r4_measure_collect(arrays->additional);
	asynchronous = sched_exec_r4_measure_collect(arrays->asynchronous);
	local_rejected = sched_exec_r4_measure_local_rejected(&additional,
							      cell->gate);
	async_rejected = cell->asynchronous_required &&
		sched_exec_r4_measure_async_rejected(&asynchronous);

	kunit_info(test,
		   "R4_E4_RESULT family=%s %s samples=%u warmups=%u operations=%u measurement_cpu=%d cpu_migrations=%u control_irqs_disabled=%u treatment_irqs_disabled=%u control_preempt_depth=%u treatment_preempt_depth=%u state_errors=%u control_min=%llu control_p50=%llu control_p95=%llu control_p99=%llu control_p999=%llu control_max=%llu treatment_min=%llu treatment_p50=%llu treatment_p95=%llu treatment_p99=%llu treatment_p999=%llu treatment_max=%llu additional_min=%llu additional_p50=%llu additional_p95=%llu additional_p99=%llu additional_p999=%llu additional_max=%llu async_min=%llu async_p50=%llu async_p95=%llu async_p99=%llu async_p999=%llu async_max=%llu local_gate=%s async_gate=%s harness_errors=%u",
		   cell->family, cell->axes, SCHED_EXEC_R4_MEASURE_PAIRS,
		   SCHED_EXEC_R4_MEASURE_WARMUP_PAIRS,
		   cell->expected_operations,
		   cell->measurement_cpu, cell->cpu_migrations,
		   cell->control_irqs_disabled,
		   cell->treatment_irqs_disabled,
		   cell->control_preempt_depth,
		   cell->treatment_preempt_depth, cell->state_errors,
		   (unsigned long long)control.minimum,
		   (unsigned long long)control.p50,
		   (unsigned long long)control.p95,
		   (unsigned long long)control.p99,
		   (unsigned long long)control.p999,
		   (unsigned long long)control.maximum,
		   (unsigned long long)treatment.minimum,
		   (unsigned long long)treatment.p50,
		   (unsigned long long)treatment.p95,
		   (unsigned long long)treatment.p99,
		   (unsigned long long)treatment.p999,
		   (unsigned long long)treatment.maximum,
		   (unsigned long long)additional.minimum,
		   (unsigned long long)additional.p50,
		   (unsigned long long)additional.p95,
		   (unsigned long long)additional.p99,
		   (unsigned long long)additional.p999,
		   (unsigned long long)additional.maximum,
		   (unsigned long long)asynchronous.minimum,
		   (unsigned long long)asynchronous.p50,
		   (unsigned long long)asynchronous.p95,
		   (unsigned long long)asynchronous.p99,
		   (unsigned long long)asynchronous.p999,
		   (unsigned long long)asynchronous.maximum,
		   local_rejected ? "reject" : "pass",
		   !cell->asynchronous_required ? "na" :
		   async_rejected ? "reject" : "pass",
		   cell->harness_errors);
	KUNIT_EXPECT_EQ(test, cell->harness_errors, 0U);
	return local_rejected || async_rejected;
}

struct sched_exec_r4_measure_fixture {
	struct sched_exec_r4_test_env *environment;
	struct sched_exec_r4_test_rq *rq[2];
	struct sched_exec_r4_test_bucket *bucket[SCHED_EXEC_R4_B_MAX];
	struct sched_exec_r4_test_projection
		*projection[SCHED_EXEC_R4_B_MAX];
	struct sched_exec_r4_test_projection *second_projection;
	struct sched_exec_r4_test_gate_work
		*gate_work[SCHED_EXEC_R4_B_MAX];
	struct sched_exec_r4_test_gate_work *outcome_gate;
	u64 *cache_ballast;
	u32 bucket_count;
	u32 active_rqs;
	u32 occupancy;
	u32 inner_load;
	u32 burst;
	u32 owner_state;
	u32 outcome;
	u32 cursor;
	u32 contribution_class;
	u32 callback_state;
	u32 observation_outcome;
	u32 integrity_errors;
};

static int
sched_exec_r4_measure_fixture_setup(struct kunit *test,
				    struct sched_exec_r4_measure_fixture *fixture,
				    u32 bucket_count, bool second_rq)
{
	struct sched_exec_r4_test_env *environment;
	u32 i;
	int ret;

	if (bucket_count > SCHED_EXEC_R4_B_MAX ||
	    (!bucket_count && second_rq))
		return -EINVAL;
	environment = sched_exec_r4_test_env_create_default(test, &ret);
	if (!environment || ret)
		return ret ?: -ENOMEM;
	ret = sched_exec_r4_test_rq_online(environment, 0);
	if (ret)
		return ret;
	fixture->environment = environment;
	fixture->rq[0] = environment->rq[0];
	if (second_rq) {
		if (nr_cpu_ids < 2)
			return -E2BIG;
		ret = sched_exec_r4_test_rq_online(environment, 1);
		if (ret)
			return ret;
		fixture->rq[1] = environment->rq[1];
	}
	for (i = 0; i < bucket_count; i++) {
		ret = sched_exec_r4_test_bucket_create(environment, i + 1,
						       &fixture->bucket[i]);
		if (ret)
			return ret;
		ret = sched_exec_r4_test_prepare(environment, fixture->bucket[i],
						 fixture->rq[0],
						 &fixture->projection[i]);
		if (ret)
			return ret;
		ret = sched_exec_r4_test_add(fixture->projection[i],
					     SCHED_EXEC_R4_TEST_QUEUED);
		if (ret)
			return ret;
	}
	if (second_rq) {
		ret = sched_exec_r4_test_prepare(environment, fixture->bucket[0],
						 fixture->rq[1],
						 &fixture->second_projection);
		if (ret)
			return ret;
		ret = sched_exec_r4_test_add(fixture->second_projection,
					     SCHED_EXEC_R4_TEST_QUEUED);
		if (ret)
			return ret;
	}
	fixture->cache_ballast = kunit_kcalloc(test, 4096,
					       sizeof(*fixture->cache_ballast),
					       GFP_KERNEL);
	if (!fixture->cache_ballast)
		return -ENOMEM;
	fixture->bucket_count = bucket_count;
	sched_exec_r4_test_drain(environment);
	return environment->protocol_errors ? -EINVAL : 0;
}

static void
sched_exec_r4_measure_touch_ballast(struct sched_exec_r4_measure_fixture *fixture)
{
	u32 count = max(fixture->occupancy, fixture->inner_load);
	u32 i;

	count = max(count, min(fixture->burst, 4096U));
	for (i = 0; i < count; i++)
		WRITE_ONCE(fixture->cache_ballast[i],
			   READ_ONCE(fixture->cache_ballast[i]) + i + 1);
	barrier();
}

static int
sched_exec_r4_measure_publication_prepare(struct sched_exec_r4_measure_cell *cell,
					  bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	u32 i;

	sched_exec_r4_test_drain(fixture->environment);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->queue_enabled = true;
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_FRESH;
	bucket->layout.generation = 100 + fixture->burst;
	bucket->layout.target_generation = bucket->layout.generation;
	bucket->layout.pass_generation = 0;
	bucket->layout.pass_membership_sequence = 0;
	bucket->layout.next_cpu_cursor = -1;
	bucket->layout.restart_required = 0;
	bucket->layout.notifier_owned = fixture->owner_state != 0;
	/* Both prepared projections retain one contribution reference. */
	refcount_set(&bucket->layout.refs,
		     3 + bucket->layout.notifier_owned);
	cpumask_clear(bucket->layout.active_rqs);
	for (i = 0; i < fixture->active_rqs; i++)
		cpumask_set_cpu(i, bucket->layout.active_rqs);
	raw_spin_unlock(&bucket->layout.membership_lock);
	sched_exec_r4_measure_touch_ballast(fixture);
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_publication_sample(struct sched_exec_r4_measure_cell *cell,
					 bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_measure_sample sample = {};
	bool queue = false;
	u64 start, end;
	int ret = 0;

	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	raw_spin_lock(&bucket->layout.membership_lock);
	if (treatment)
		ret = sched_exec_r4_test_publish_locked(bucket, &queue);
	else
		barrier();
	raw_spin_unlock(&bucket->layout.membership_lock);
	end = local_clock();
	if (ret)
		fixture->integrity_errors++;
	sample.clock_error = end < start;
	sample.elapsed_ns = end >= start ? end - start : 0;
	sample.logical_operations = treatment ? 1 : 0;
	/* Queueing is deliberately outside the measured critical section. */
	if (treatment && queue) {
		raw_spin_lock(&bucket->layout.membership_lock);
		bucket->layout.notifier_owned = 0;
		refcount_dec(&bucket->layout.refs);
		raw_spin_unlock(&bucket->layout.membership_lock);
	}
	return sample;
}

static void sched_exec_r4_measure_publication_case(struct kunit *test)
{
	static const u32 active_rqs[] = { 0, 1, 2 };
	static const u32 occupancies[] = { 1, 8, 32, 64 };
	static const u32 inner_loads[] = { 0, 1, 64, 4096 };
	static const u32 bursts[] = { 1, 64, 4096 };
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "publication",
		.fixture = &fixture,
		.prepare = sched_exec_r4_measure_publication_prepare,
		.sample = sched_exec_r4_measure_publication_sample,
		.gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
		.expected_operations = 1,
	};
	u32 rows = 0, rejected = 0;
	u32 a, o, n, b, owner;
	int ret;

	ret = sched_exec_r4_measure_fixture_setup(test, &fixture, 1, true);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (a = 0; a < ARRAY_SIZE(active_rqs); a++)
		for (o = 0; o < ARRAY_SIZE(occupancies); o++)
			for (n = 0; n < ARRAY_SIZE(inner_loads); n++)
				for (b = 0; b < ARRAY_SIZE(bursts); b++)
					for (owner = 0; owner < 2; owner++) {
						fixture.active_rqs = active_rqs[a];
						fixture.occupancy = occupancies[o];
						fixture.inner_load = inner_loads[n];
						fixture.burst = bursts[b];
						fixture.owner_state = owner;
						scnprintf(cell.axes, sizeof(cell.axes),
							  "active_rqs=%u occupancy=%u inner=%u burst=%u owner=%s",
							  active_rqs[a], occupancies[o],
							  inner_loads[n], bursts[b],
							  owner ? "owned_restart" : "clear");
						rejected += sched_exec_r4_measure_run(test,
										 &cell, &arrays);
						rows++;
					}
	KUNIT_EXPECT_EQ(test, rows, 288U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=publication rows=%u rejected_cells=%u harness_errors=%u",
		   rows, rejected, fixture.integrity_errors);
}

static void
sched_exec_r4_measure_clear_dirty(struct sched_exec_r4_measure_fixture *fixture)
{
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	unsigned long flags;
	u32 i;

	raw_spin_lock_irqsave(&rq->lock, flags);
	for (i = 0; i < fixture->bucket_count; i++)
		sched_exec_r4_test_drop_dirty_locked(fixture->projection[i]);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
}

static int
sched_exec_r4_measure_picker_prepare(struct sched_exec_r4_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_projection *projection = fixture->projection[0];
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	unsigned long flags;

	sched_exec_r4_test_drain(fixture->environment);
	sched_exec_r4_measure_clear_dirty(fixture);
	raw_spin_lock_irqsave(&rq->lock, flags);
	rq->layout.accepting = 1;
	rq->queue_enabled = true;
	rq->layout.latest_generation = 1;
	rq->layout.recovery_owned = fixture->owner_state != 0;
	projection->layout.desired_generation = 100 + fixture->burst;
	projection->layout.observed_generation = 1;
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	if (fixture->owner_state == 2) {
		reinit_completion(&rq->recovery_entered);
		reinit_completion(&rq->recovery_release);
		rq->hold_recovery_entry = true;
		if (!queue_work(fixture->environment->workqueue,
				&rq->layout.recovery_work))
			return -EBUSY;
		atomic_inc(&rq->work_queues);
		if (!sched_exec_r4_test_wait(&rq->recovery_entered))
			return -ETIMEDOUT;
	}
	sched_exec_r4_measure_touch_ballast(fixture);
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_picker_sample(struct sched_exec_r4_measure_cell *cell,
				    bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_projection *projection = fixture->projection[0];
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_measure_sample sample = {};
	unsigned long flags;
	u64 start, end;
	bool prequeued = false;

	local_irq_save(flags);
	raw_spin_lock(&rq->lock);
	if (fixture->owner_state == 1)
		prequeued = irq_work_queue(&rq->layout.dispatch_irq_work);
	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	if (treatment)
		sched_exec_r4_test_kick_locked(projection);
	else
		barrier();
	end = local_clock();
	raw_spin_unlock(&rq->lock);
	local_irq_restore(flags);
	if (fixture->owner_state == 1 && !prequeued)
		fixture->integrity_errors++;
	if (fixture->owner_state == 2)
		complete(&rq->recovery_release);
	irq_work_sync(&rq->layout.dispatch_irq_work);
	sched_exec_r4_test_drain(fixture->environment);
	sample.clock_error = end < start;
	sample.elapsed_ns = end >= start ? end - start : 0;
	sample.logical_operations = treatment ? 1 : 0;
	return sample;
}

static void sched_exec_r4_measure_picker_case(struct kunit *test)
{
	static const u32 occupancies[] = { 1, 8, 32, 64 };
	static const u32 inner_loads[] = { 0, 1, 64, 4096 };
	static const u32 bursts[] = { 1, 64, 4096 };
	static const char * const owners[] = {
		"idle", "dirty_irq_pending", "work_running",
	};
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "picker_kick",
		.fixture = &fixture,
		.prepare = sched_exec_r4_measure_picker_prepare,
		.sample = sched_exec_r4_measure_picker_sample,
		.gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
		.expected_operations = 1,
	};
	u32 rows = 0, rejected = 0;
	u32 o, n, b, owner;
	int ret;

	ret = sched_exec_r4_measure_fixture_setup(test, &fixture, 1, false);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (o = 0; o < ARRAY_SIZE(occupancies); o++)
		for (n = 0; n < ARRAY_SIZE(inner_loads); n++)
			for (b = 0; b < ARRAY_SIZE(bursts); b++)
				for (owner = 0; owner < ARRAY_SIZE(owners); owner++) {
					fixture.occupancy = occupancies[o];
					fixture.inner_load = inner_loads[n];
					fixture.burst = bursts[b];
					fixture.owner_state = owner;
					scnprintf(cell.axes, sizeof(cell.axes),
						  "occupancy=%u inner=%u burst=%u owner=%s",
						  occupancies[o], inner_loads[n],
						  bursts[b], owners[owner]);
					rejected += sched_exec_r4_measure_run(test, &cell,
								  &arrays);
					rows++;
				}
	KUNIT_EXPECT_EQ(test, rows, 144U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=picker_kick rows=%u rejected_cells=%u harness_errors=%u",
		   rows, rejected, fixture.integrity_errors);
}

static void
sched_exec_r4_measure_release_gate_work(struct sched_exec_r4_measure_fixture *fixture)
{
	u32 i;

	for (i = 0; i < fixture->occupancy; i++)
		if (fixture->gate_work[i])
			complete(&fixture->gate_work[i]->release);
	if (fixture->outcome_gate)
		complete(&fixture->outcome_gate->release);
}

static int
sched_exec_r4_measure_irq_prepare(struct sched_exec_r4_measure_cell *cell,
				  bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	u32 i;

	sched_exec_r4_measure_release_gate_work(fixture);
	sched_exec_r4_test_drain(fixture->environment);
	rq->layout.recovery_owned = 1;
	if (fixture->outcome == 1) {
		struct sched_exec_r4_test_gate_work *gate =
			fixture->outcome_gate;

		reinit_completion(&gate->entered);
		reinit_completion(&gate->release);
		reinit_completion(&gate->done);
		if (!queue_work(fixture->environment->workqueue, &gate->work))
			return -EBUSY;
		if (!sched_exec_r4_test_wait(&gate->entered))
			return -ETIMEDOUT;
	}
	if (fixture->outcome == 2) {
		reinit_completion(&rq->recovery_entered);
		reinit_completion(&rq->recovery_release);
		rq->hold_recovery_entry = true;
		if (!queue_work(fixture->environment->workqueue,
				&rq->layout.recovery_work))
			return -EBUSY;
		atomic_inc(&rq->work_queues);
		if (!sched_exec_r4_test_wait(&rq->recovery_entered))
			return -ETIMEDOUT;
	}
	for (i = 0; i < fixture->occupancy; i++) {
		struct sched_exec_r4_test_gate_work *gate =
			fixture->gate_work[i];

		reinit_completion(&gate->entered);
		reinit_completion(&gate->release);
		reinit_completion(&gate->done);
		if (i)
			complete(&gate->release);
		if (!queue_work(fixture->environment->workqueue, &gate->work))
			return -EBUSY;
	}
	/* Only the queued outcome can let unrelated work enter this serial WQ. */
	if (!fixture->outcome && fixture->occupancy &&
	    !sched_exec_r4_test_wait(&fixture->gate_work[0]->entered))
		return -ETIMEDOUT;
	if (fixture->outcome == 1) {
		if (!queue_work(fixture->environment->workqueue,
				&rq->layout.recovery_work))
			return -EBUSY;
		atomic_inc(&rq->work_queues);
	}
	reinit_completion(&rq->measure_irq_done);
	rq->measure_irq_active = true;
	rq->measure_irq_control = !treatment;
	rq->measure_irq_clock_error = false;
	rq->measure_irq_irqs_disabled = false;
	rq->measure_irq_preempt_depth = 0;
	rq->measure_irq_cpu = -1;
	rq->measure_irq_operations = 0;
	rq->measure_irq_elapsed_ns = 0;
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_irq_sample(struct sched_exec_r4_measure_cell *cell,
				 bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_measure_sample sample = {};
	bool queued;

	queued = irq_work_queue(&rq->layout.dispatch_irq_work);
	if (!queued)
		fixture->integrity_errors++;
	irq_work_sync(&rq->layout.dispatch_irq_work);
	if (!sched_exec_r4_test_wait(&rq->measure_irq_done))
		fixture->integrity_errors++;
	sample.elapsed_ns = rq->measure_irq_elapsed_ns;
	sample.clock_error = rq->measure_irq_clock_error;
	sample.irqs_disabled = rq->measure_irq_irqs_disabled;
	sample.preempt_depth = rq->measure_irq_preempt_depth;
	sample.cpu = rq->measure_irq_cpu;
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.logical_operations = rq->measure_irq_operations;
	rq->measure_irq_active = false;
	if (fixture->outcome == 2)
		complete(&rq->recovery_release);
	sched_exec_r4_measure_release_gate_work(fixture);
	sched_exec_r4_test_drain(fixture->environment);
	return sample;
}

static void sched_exec_r4_measure_irq_case(struct kunit *test)
{
	static const char * const outcomes[] = {
		"queued", "false_pending", "false_running",
	};
	static const u32 depths[] = { 0, 1, 64 };
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "irq_dispatch",
		.fixture = &fixture,
		.prepare = sched_exec_r4_measure_irq_prepare,
		.sample = sched_exec_r4_measure_irq_sample,
		.gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
		.expected_operations = 1,
	};
	u32 rows = 0, rejected = 0;
	u32 outcome, depth, i;
	int ret;

	ret = sched_exec_r4_measure_fixture_setup(test, &fixture, 1, false);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (i = 0; i < ARRAY_SIZE(fixture.gate_work); i++) {
		fixture.gate_work[i] = sched_exec_r4_test_gate_create(test);
		KUNIT_ASSERT_NOT_NULL(test, fixture.gate_work[i]);
	}
	fixture.outcome_gate = sched_exec_r4_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture.outcome_gate);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (outcome = 0; outcome < ARRAY_SIZE(outcomes); outcome++)
		for (depth = 0; depth < ARRAY_SIZE(depths); depth++) {
			fixture.outcome = outcome;
			fixture.occupancy = depths[depth];
			scnprintf(cell.axes, sizeof(cell.axes),
				  "queue_work=%s unrelated_depth=%u",
				  outcomes[outcome], depths[depth]);
			rejected += sched_exec_r4_measure_run(test, &cell,
							  &arrays);
			rows++;
		}
	sched_exec_r4_measure_release_gate_work(&fixture);
	KUNIT_EXPECT_EQ(test, rows, 9U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=irq_dispatch rows=%u rejected_cells=%u harness_errors=%u",
		   rows, rejected, fixture.integrity_errors);
}

static int
sched_exec_r4_measure_recovery_prepare(struct sched_exec_r4_measure_cell *cell,
				       bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_test_projection *target = fixture->projection[0];
	unsigned long flags;
	u32 i;

	sched_exec_r4_test_drain(fixture->environment);
	sched_exec_r4_measure_clear_dirty(fixture);
	raw_spin_lock_irqsave(&rq->lock, flags);
	rq->layout.accepting = 1;
	rq->queue_enabled = true;
	rq->layout.recovery_owned = 1;
	rq->layout.latest_generation = 200;
	for (i = 0; i < fixture->burst; i++) {
		struct sched_exec_r4_test_projection *projection =
			fixture->projection[i];

		projection->layout.desired_generation = 200;
		projection->layout.observed_generation = 199;
		projection->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
		projection->bucket->queue_enabled = true;
		projection->bucket->layout.state =
			SCHED_EXEC_R4_BUCKET_STALE;
		sched_exec_r4_test_dirty_locked(projection);
	}
	raw_spin_lock(&target->bucket->layout.membership_lock);
	memset(target->contribution, 0, sizeof(target->contribution));
	target->contribution[fixture->contribution_class] = 1;
	target->layout.contributions = 1;
	if (fixture->outcome == 1) {
		target->bucket->layout.generation++;
		target->layout.desired_generation =
			target->bucket->layout.generation;
	} else if (fixture->outcome == 2) {
		target->bucket->layout.state = SCHED_EXEC_R4_BUCKET_BLOCKED;
	}
	raw_spin_unlock(&target->bucket->layout.membership_lock);
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	sched_exec_r4_measure_touch_ballast(fixture);
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_recovery_sample(struct sched_exec_r4_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_measure_sample sample = {};
	unsigned long flags;
	u64 start, end;

	local_irq_save(flags);
	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	raw_spin_lock(&rq->lock);
	if (treatment) {
		if (!sched_exec_r4_test_recover_one_locked(rq))
			fixture->integrity_errors++;
	} else {
		raw_spin_lock(&bucket->layout.membership_lock);
		barrier();
		raw_spin_unlock(&bucket->layout.membership_lock);
	}
	raw_spin_unlock(&rq->lock);
	end = local_clock();
	local_irq_restore(flags);
	sample.clock_error = end < start;
	sample.elapsed_ns = end >= start ? end - start : 0;
	sample.logical_operations = treatment ? 1 : 0;
	return sample;
}

static void sched_exec_r4_measure_recovery_case(struct kunit *test)
{
	static const u32 dirty_depths[] = { 1, 8, 32, 64 };
	static const u32 occupancies[] = { 1, 8, 32, 64 };
	static const char * const classes[] = {
		"queued", "delayed", "current",
	};
	static const char * const outcomes[] = {
		"settle", "republished_race", "blocked",
	};
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "recovery",
		.fixture = &fixture,
		.prepare = sched_exec_r4_measure_recovery_prepare,
		.sample = sched_exec_r4_measure_recovery_sample,
		.gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
		.expected_operations = 1,
	};
	u32 rows = 0, rejected = 0;
	u32 d, o, class, outcome;
	int ret;

	ret = sched_exec_r4_measure_fixture_setup(test, &fixture,
						  SCHED_EXEC_R4_B_MAX, false);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (d = 0; d < ARRAY_SIZE(dirty_depths); d++)
		for (o = 0; o < ARRAY_SIZE(occupancies); o++)
			for (class = 0; class < ARRAY_SIZE(classes); class++)
				for (outcome = 0; outcome < ARRAY_SIZE(outcomes);
				     outcome++) {
					fixture.burst = dirty_depths[d];
					fixture.occupancy = occupancies[o];
					fixture.contribution_class = class;
					fixture.outcome = outcome;
					scnprintf(cell.axes, sizeof(cell.axes),
						  "dirty_depth=%u occupancy=%u class=%s outcome=%s",
						  dirty_depths[d], occupancies[o],
						  classes[class], outcomes[outcome]);
					rejected += sched_exec_r4_measure_run(test, &cell,
								  &arrays);
					rows++;
				}
	sched_exec_r4_measure_clear_dirty(&fixture);
	KUNIT_EXPECT_EQ(test, rows, 144U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=recovery rows=%u rejected_cells=%u harness_errors=%u",
		   rows, rejected, fixture.integrity_errors);
}

static int
sched_exec_r4_measure_notifier_prepare(struct sched_exec_r4_measure_cell *cell,
				       bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_test_projection *projection[2] = {
		fixture->projection[0], fixture->second_projection,
	};
	u32 i;

	sched_exec_r4_test_drain(fixture->environment);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->queue_enabled = true;
	bucket->layout.state = SCHED_EXEC_R4_BUCKET_STALE;
	bucket->layout.generation = 300;
	bucket->layout.target_generation = 300;
	bucket->layout.membership_sequence = 20;
	bucket->layout.pass_generation = 300;
	bucket->layout.pass_membership_sequence =
		fixture->outcome ? 19 : 20;
	bucket->layout.restart_required = fixture->outcome != 0;
	bucket->layout.notifier_owned = 1;
	bucket->layout.next_cpu_cursor = fixture->cursor == 0 ? -1 :
		fixture->cursor == 1 ?
		(fixture->active_rqs > 1 ? 0 : -1) :
		fixture->active_rqs - 1;
	refcount_set(&bucket->layout.refs, 4);
	cpumask_clear(bucket->layout.active_rqs);
	for (i = 0; i < fixture->active_rqs; i++) {
		struct sched_exec_r4_test_projection *p = projection[i];

		cpumask_set_cpu(i, bucket->layout.active_rqs);
		memset(p->contribution, 0, sizeof(p->contribution));
		p->contribution[fixture->contribution_class] = 1;
		p->layout.contributions = 1;
		p->layout.desired_generation = 299;
		p->layout.observed_generation = 299;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	for (i = 0; i < fixture->active_rqs; i++) {
		unsigned long flags;

		raw_spin_lock_irqsave(&fixture->rq[i]->lock, flags);
		fixture->rq[i]->layout.accepting = 1;
		fixture->rq[i]->queue_enabled = true;
		fixture->rq[i]->layout.recovery_owned = fixture->owner_state != 0;
		raw_spin_unlock_irqrestore(&fixture->rq[i]->lock, flags);
	}
	return 0;
}

static void
sched_exec_r4_measure_notifier_control(struct sched_exec_r4_measure_fixture *fixture)
{
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_test_projection *projection = NULL;
	unsigned int cpu;

	raw_spin_lock(&bucket->layout.membership_lock);
	cpu = cpumask_next(bucket->layout.next_cpu_cursor,
			   bucket->layout.active_rqs);
	if (cpu < nr_cpu_ids) {
		projection = sched_exec_r4_test_lookup(bucket, cpu);
		if (projection &&
		    refcount_inc_not_zero(&projection->layout.refs))
			projection->notifier_refs++;
		else
			projection = NULL;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	if (projection) {
		unsigned long flags;

		raw_spin_lock_irqsave(&projection->rq->lock, flags);
		barrier();
		raw_spin_unlock_irqrestore(&projection->rq->lock, flags);
		raw_spin_lock(&bucket->layout.membership_lock);
		projection->notifier_refs--;
		refcount_dec(&projection->layout.refs);
		barrier();
		raw_spin_unlock(&bucket->layout.membership_lock);
	} else {
		raw_spin_lock(&bucket->layout.membership_lock);
		barrier();
		raw_spin_unlock(&bucket->layout.membership_lock);
	}
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_notifier_sample(struct sched_exec_r4_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_measure_sample sample = {};
	u64 start, end;
	u32 i;

	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	if (treatment)
		sched_exec_r4_test_notifier_quantum(bucket);
	else
		sched_exec_r4_measure_notifier_control(fixture);
	end = local_clock();
	sample.clock_error = end < start;
	sample.elapsed_ns = end >= start ? end - start : 0;
	sample.logical_operations = treatment ? 1 : 0;
	/* Requeueing and control-shell reset are outside the measured quantum. */
	raw_spin_lock(&bucket->layout.membership_lock);
	if (bucket->layout.notifier_owned) {
		bucket->layout.notifier_owned = 0;
		refcount_dec(&bucket->layout.refs);
	}
	bucket->layout.pass_generation = 0;
	bucket->layout.next_cpu_cursor = -1;
	raw_spin_unlock(&bucket->layout.membership_lock);
	for (i = 0; i < fixture->active_rqs; i++)
		irq_work_sync(&fixture->rq[i]->layout.dispatch_irq_work);
	sched_exec_r4_test_drain(fixture->environment);
	return sample;
}

static void sched_exec_r4_measure_notifier_case(struct kunit *test)
{
	static const u32 active_rqs[] = { 1, 2 };
	static const char * const cursors[] = {
		"first", "last", "end_of_pass",
	};
	static const char * const membership[] = {
		"stable", "changed_restart",
	};
	static const char * const classes[] = { "queued", "current" };
	static const char * const owners[] = { "idle", "coalesced" };
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell *cell;
	u32 rows = 0, rejected = 0;
	u32 a, cursor, changed, class, owner;
	int ret;

	cell = kunit_kzalloc(test, sizeof(*cell), GFP_KERNEL);
	KUNIT_ASSERT_NOT_NULL(test, cell);
	cell->family = "notifier";
	cell->fixture = &fixture;
	cell->prepare = sched_exec_r4_measure_notifier_prepare;
	cell->sample = sched_exec_r4_measure_notifier_sample;
	cell->gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE;
	cell->expected_operations = 1;
	ret = sched_exec_r4_measure_fixture_setup(test, &fixture, 1, true);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (a = 0; a < ARRAY_SIZE(active_rqs); a++)
		for (cursor = 0; cursor < ARRAY_SIZE(cursors); cursor++)
			for (changed = 0; changed < ARRAY_SIZE(membership);
			     changed++)
				for (class = 0; class < ARRAY_SIZE(classes);
				     class++)
					for (owner = 0; owner < ARRAY_SIZE(owners);
					     owner++) {
						fixture.active_rqs = active_rqs[a];
						fixture.cursor = cursor;
						fixture.outcome = changed;
						fixture.contribution_class = class ?
							SCHED_EXEC_R4_TEST_CURRENT :
							SCHED_EXEC_R4_TEST_QUEUED;
						fixture.owner_state = owner;
						scnprintf(cell->axes, sizeof(cell->axes),
							  "active_rqs=%u cursor=%s membership=%s class=%s owner=%s",
							  active_rqs[a], cursors[cursor],
							  membership[changed], classes[class],
							  owners[owner]);
						rejected += sched_exec_r4_measure_run(test,
										 cell, &arrays);
						rows++;
					}
	KUNIT_EXPECT_EQ(test, rows, 48U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=notifier rows=%u rejected_cells=%u harness_errors=%u logical_final_bound=2*A",
		   rows, rejected, fixture.integrity_errors);
}

static int
sched_exec_r4_measure_current_prepare(struct sched_exec_r4_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	unsigned long flags;

	sched_exec_r4_test_drain(fixture->environment);
	raw_spin_lock_irqsave(&rq->lock, flags);
	rq->request_sequence = 1000 + fixture->burst;
	rq->observed_request_sequence = rq->request_sequence;
	rq->observation_sequence = 2000 + fixture->burst;
	rq->current_token = 1;
	rq->layout.recovery_owned = fixture->owner_state != 0;
	raw_spin_unlock_irqrestore(&rq->lock, flags);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (fixture->outcome && !bucket->layout.notifier_owned) {
		bucket->layout.notifier_owned = 1;
		refcount_inc(&bucket->layout.refs);
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	sched_exec_r4_measure_touch_ballast(fixture);
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_current_sample(struct sched_exec_r4_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_bucket *bucket = fixture->bucket[0];
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_measure_sample sample = {};
	u64 request_before, observation_before;
	u64 start, local_end, observation_end;
	unsigned long flags;
	u64 token;
	int ret;

	request_before = READ_ONCE(rq->request_sequence);
	observation_before = READ_ONCE(rq->observation_sequence);
	local_irq_save(flags);
	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	raw_spin_lock(&rq->lock);
	if (treatment)
		sched_exec_r4_test_request_current_locked(rq);
	else
		barrier();
	raw_spin_unlock(&rq->lock);
	local_end = local_clock();
	local_irq_restore(flags);
	/* Give the later observation its own scheduling and lock acquisition. */
	cond_resched();
	if (!treatment) {
		raw_spin_lock_irqsave(&rq->lock, flags);
		sched_exec_r4_test_request_current_locked(rq);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}
	token = fixture->observation_outcome ? rq->current_token :
		rq->current_token + 1;
	ret = sched_exec_r4_test_observe_current(rq, token,
						 fixture->observation_outcome != 0);
	observation_end = local_clock();
	if (ret || rq->request_sequence != request_before + 1 ||
	    rq->observed_request_sequence != rq->request_sequence ||
	    rq->observation_sequence != observation_before + 1)
		fixture->integrity_errors++;
	raw_spin_lock(&bucket->layout.membership_lock);
	if (bucket->layout.notifier_owned) {
		bucket->layout.notifier_owned = 0;
		refcount_dec(&bucket->layout.refs);
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	sample.clock_error = local_end < start || observation_end < start;
	sample.elapsed_ns = local_end >= start ? local_end - start : 0;
	sample.asynchronous_ns = treatment && observation_end >= start ?
		observation_end - start : 0;
	sample.logical_operations = treatment ? 1 : 0;
	return sample;
}

static void sched_exec_r4_measure_current_case(struct kunit *test)
{
	static const char * const sources[] = { "recovery", "notifier" };
	static const char * const observations[] = {
		"current_changed", "same_current_revalidated",
	};
	static const char * const owners[] = { "idle", "coalesced" };
	static const u32 bursts[] = { 1, 64, 4096 };
	struct sched_exec_r4_measure_fixture fixture = {};
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "current_stop",
		.fixture = &fixture,
		.prepare = sched_exec_r4_measure_current_prepare,
		.sample = sched_exec_r4_measure_current_sample,
		.gate = SCHED_EXEC_R4_MEASURE_LOCAL_GATE,
		.expected_operations = 1,
		.asynchronous_required = true,
	};
	u32 rows = 0, rejected = 0;
	u32 source, observation, owner, burst;
	int ret;

	ret = sched_exec_r4_measure_fixture_setup(test, &fixture, 1, false);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (source = 0; source < ARRAY_SIZE(sources); source++)
		for (observation = 0;
		     observation < ARRAY_SIZE(observations); observation++)
			for (owner = 0; owner < ARRAY_SIZE(owners); owner++)
				for (burst = 0; burst < ARRAY_SIZE(bursts);
				     burst++) {
					fixture.outcome = source;
					fixture.observation_outcome = observation;
					fixture.owner_state = owner;
					fixture.burst = bursts[burst];
					scnprintf(cell.axes, sizeof(cell.axes),
						  "source=%s observation=%s owner=%s burst=%u",
						  sources[source], observations[observation],
						  owners[owner], bursts[burst]);
					rejected += sched_exec_r4_measure_run(test, &cell,
								  &arrays);
					rows++;
				}
	KUNIT_EXPECT_EQ(test, rows, 24U);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=current_stop rows=%u rejected_cells=%u harness_errors=%u availability_only=1",
		   rows, rejected, fixture.integrity_errors);
}

static void
sched_exec_r4_measure_offline_release(struct sched_exec_r4_measure_fixture *fixture)
{
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];

	if (fixture->callback_state == 2 && fixture->outcome_gate)
		complete(&fixture->outcome_gate->release);
	if (fixture->callback_state == 3)
		complete(&rq->recovery_release);
	if (fixture->callback_state == 4)
		complete(&rq->recovery_final_release);
}

static int
sched_exec_r4_measure_offline_prepare(struct sched_exec_r4_measure_cell *cell,
				      bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	unsigned long flags;
	u32 i, class;
	int ret;

	sched_exec_r4_measure_offline_release(fixture);
	sched_exec_r4_test_drain(fixture->environment);
	ret = sched_exec_r4_test_rq_offline(fixture->environment, 0);
	if (ret)
		return ret;
	ret = sched_exec_r4_test_rq_online(fixture->environment, 0);
	if (ret)
		return ret;
	for (i = 0; i < fixture->bucket_count; i++) {
		struct sched_exec_r4_test_bucket *bucket = fixture->bucket[i];

		raw_spin_lock(&bucket->layout.membership_lock);
		bucket->queue_enabled = true;
		bucket->layout.state = SCHED_EXEC_R4_BUCKET_FRESH;
		raw_spin_unlock(&bucket->layout.membership_lock);
		for (class = 0; class < SCHED_EXEC_R4_TEST_NR_CONTRIBUTIONS;
		     class++) {
			ret = sched_exec_r4_test_add(fixture->projection[i], class);
			if (ret)
				return ret;
		}
	}
	sched_exec_r4_test_drain(fixture->environment);
	if (!fixture->callback_state)
		return 0;
	if (fixture->bucket_count) {
		raw_spin_lock_irqsave(&rq->lock, flags);
		fixture->projection[0]->layout.desired_generation++;
		sched_exec_r4_test_dirty_locked(fixture->projection[0]);
		rq->layout.recovery_owned = 1;
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	} else {
		raw_spin_lock_irqsave(&rq->lock, flags);
		rq->layout.recovery_owned = 1;
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}
	if (fixture->callback_state == 1)
		return 0;
	if (fixture->callback_state == 2) {
		struct sched_exec_r4_test_gate_work *gate =
			fixture->outcome_gate;

		reinit_completion(&gate->entered);
		reinit_completion(&gate->release);
		reinit_completion(&gate->done);
		if (!queue_work(fixture->environment->workqueue, &gate->work))
			return -EBUSY;
		if (!sched_exec_r4_test_wait(&gate->entered))
			return -ETIMEDOUT;
		if (!queue_work(fixture->environment->workqueue,
				&rq->layout.recovery_work))
			return -EBUSY;
		atomic_inc(&rq->work_queues);
		return 0;
	}
	if (fixture->callback_state == 3) {
		reinit_completion(&rq->recovery_entered);
		reinit_completion(&rq->recovery_release);
		rq->hold_recovery_entry = true;
		if (!queue_work(fixture->environment->workqueue,
				&rq->layout.recovery_work))
			return -EBUSY;
		atomic_inc(&rq->work_queues);
		return sched_exec_r4_test_wait(&rq->recovery_entered) ?
			0 : -ETIMEDOUT;
	}
	reinit_completion(&rq->recovery_final);
	reinit_completion(&rq->recovery_final_release);
	rq->hold_recovery_final = true;
	if (!queue_work(fixture->environment->workqueue,
			&rq->layout.recovery_work))
		return -EBUSY;
	atomic_inc(&rq->work_queues);
	if (!sched_exec_r4_test_wait(&rq->recovery_final))
		return -ETIMEDOUT;
	if (fixture->bucket_count) {
		raw_spin_lock_irqsave(&rq->lock, flags);
		fixture->projection[0]->layout.desired_generation++;
		sched_exec_r4_test_dirty_locked(fixture->projection[0]);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
	}
	return 0;
}

static struct sched_exec_r4_measure_sample
sched_exec_r4_measure_offline_sample(struct sched_exec_r4_measure_cell *cell,
				     bool treatment)
{
	struct sched_exec_r4_measure_fixture *fixture = cell->fixture;
	struct sched_exec_r4_test_rq *rq = fixture->rq[0];
	struct sched_exec_r4_measure_sample sample = {};
	struct sched_exec_r4_test_bucket *hidden_bucket = NULL;
	unsigned long flags;
	bool irq_queued = true;
	bool hidden;
	u64 start, local_end, drain_start, drain_end;
	u32 visits = 0, cleanup_visits;

	hidden = !fixture->occupancy;
	if (hidden) {
		hidden_bucket = fixture->bucket[0];
		fixture->environment->buckets[hidden_bucket->environment_index] =
			NULL;
	}
	local_irq_save(flags);
	if (fixture->callback_state == 1)
		irq_queued = irq_work_queue(&rq->layout.dispatch_irq_work);
	start = local_clock();
	sample.cpu = raw_smp_processor_id();
	sample.cpu_migration = sample.cpu != cell->measurement_cpu;
	sample.irqs_disabled = irqs_disabled();
	sample.preempt_depth = preempt_count();
	raw_spin_lock(&rq->lock);
	if (treatment)
		visits = sched_exec_r4_test_rq_offline_locked(fixture->environment,
							      rq);
	else
		barrier();
	raw_spin_unlock(&rq->lock);
	local_end = local_clock();
	local_irq_restore(flags);
	if (hidden)
		fixture->environment->buckets[hidden_bucket->environment_index] =
			hidden_bucket;
	if (!irq_queued)
		fixture->integrity_errors++;
	/* Control and hidden-scaffold cleanup occur only after local timing. */
	if (!treatment || hidden) {
		raw_spin_lock_irqsave(&rq->lock, flags);
		cleanup_visits = sched_exec_r4_test_rq_offline_locked(fixture->environment,
								      rq);
		raw_spin_unlock_irqrestore(&rq->lock, flags);
		if (cleanup_visits != fixture->bucket_count)
			fixture->integrity_errors++;
	}
	drain_start = local_clock();
	if (fixture->callback_state != 2)
		sched_exec_r4_measure_offline_release(fixture);
	sched_exec_r4_test_rq_offline_drain(fixture->environment, rq);
	sched_exec_r4_measure_offline_release(fixture);
	sched_exec_r4_test_drain(fixture->environment);
	drain_end = local_clock();
	if ((treatment ? visits != fixture->occupancy : visits != 0) ||
	    rq->layout.dirty_depth ||
	    rq->layout.recovery_owned || rq->layout.accepting ||
	    sched_exec_r4_test_work_pending(rq) ||
	    atomic_read(&rq->work_running))
		fixture->integrity_errors++;
	sample.clock_error = local_end < start || drain_end < drain_start;
	sample.elapsed_ns = local_end >= start ? local_end - start : 0;
	sample.asynchronous_ns = treatment && drain_end >= drain_start ?
		drain_end - drain_start : 0;
	sample.logical_operations = treatment ? visits : 0;
	return sample;
}

static void sched_exec_r4_measure_offline_case(struct kunit *test)
{
	static const u32 occupancies[] = { 0, 1, 8, 32, 64 };
	static const char * const callback_states[] = {
		"idle", "irq_pending", "work_pending", "work_running",
		"self_requeue",
	};
	struct sched_exec_r4_measure_fixture *fixtures;
	struct sched_exec_r4_measure_arrays arrays = {};
	struct sched_exec_r4_measure_cell cell = {
		.family = "offline",
		.prepare = sched_exec_r4_measure_offline_prepare,
		.sample = sched_exec_r4_measure_offline_sample,
		.gate = SCHED_EXEC_R4_MEASURE_OFFLINE_GATE,
		.asynchronous_required = true,
	};
	u32 rows = 0, rejected = 0;
	u32 integrity_errors = 0;
	u32 occupancy, state;
	int ret;

	fixtures = kunit_kcalloc(test, ARRAY_SIZE(occupancies),
				 sizeof(*fixtures), GFP_KERNEL);
	KUNIT_ASSERT_NOT_NULL(test, fixtures);
	ret = sched_exec_r4_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (occupancy = 0; occupancy < ARRAY_SIZE(occupancies);
	     occupancy++) {
		struct sched_exec_r4_measure_fixture *fixture =
			&fixtures[occupancy];

		ret = sched_exec_r4_measure_fixture_setup(test, fixture,
							  max(occupancies[occupancy], 1U),
							  false);
		KUNIT_ASSERT_EQ(test, ret, 0);
		fixture->outcome_gate = sched_exec_r4_test_gate_create(test);
		KUNIT_ASSERT_NOT_NULL(test, fixture->outcome_gate);
		for (state = 0; state < ARRAY_SIZE(callback_states); state++) {
			fixture->callback_state = state;
			fixture->occupancy = occupancies[occupancy];
			cell.fixture = fixture;
			cell.expected_operations = occupancies[occupancy];
			scnprintf(cell.axes, sizeof(cell.axes),
				  "occupancy=%u callback=%s",
				  occupancies[occupancy], callback_states[state]);
			rejected += sched_exec_r4_measure_run(test, &cell,
							  &arrays);
			rows++;
		}
		integrity_errors += fixture->integrity_errors;
	}
	KUNIT_EXPECT_EQ(test, rows, 25U);
	KUNIT_EXPECT_EQ(test, integrity_errors, 0U);
	kunit_info(test,
		   "R4_E4_SUMMARY family=offline rows=%u rejected_cells=%u harness_errors=%u availability_only=1",
		   rows, rejected, integrity_errors);
}

static struct kunit_case sched_exec_r4_measure_test_cases[] = {
	KUNIT_CASE(sched_exec_r4_measure_publication_case),
	KUNIT_CASE(sched_exec_r4_measure_picker_case),
	KUNIT_CASE(sched_exec_r4_measure_irq_case),
	KUNIT_CASE(sched_exec_r4_measure_recovery_case),
	KUNIT_CASE(sched_exec_r4_measure_notifier_case),
	KUNIT_CASE(sched_exec_r4_measure_current_case),
	KUNIT_CASE(sched_exec_r4_measure_offline_case),
	{}
};

static struct kunit_suite sched_exec_r4_measure_test_suite = {
	.name = "sched_exec_lease_r4_measure",
	.test_cases = sched_exec_r4_measure_test_cases,
};

kunit_test_suites(&sched_exec_r4_measure_test_suite);

#endif /* CONFIG_SCHED_EXEC_LEASE_R4_MEASURE_KUNIT_TEST */
#endif /* CONFIG_SCHED_EXEC_LEASE_R4_KUNIT_TEST */

static inline enum sched_exec_validation_result
sched_exec_allow_all_validation(void)
{
	return SCHED_EXEC_VALIDATION_ALLOW;
}

#define SCHED_EXEC_DEFAULT_DOMAIN_ID		0
#define SCHED_EXEC_DEFAULT_DOMAIN_EPOCH		0
#define SCHED_EXEC_TASK_F_EXITING		(1UL << 0)
#define SCHED_EXEC_GENERATION_MAX		(~(sched_exec_generation_t)0)

static sched_exec_generation_t
sched_exec_generation_next(sched_exec_generation_t generation)
{
	if (generation == SCHED_EXEC_GENERATION_MAX)
		return generation;

	return generation + 1;
}

/*
 * These lifecycle helpers are already called from fork, exec, and exit paths.
 * Later no-behavior patches may document their contract, but must not change
 * their statements, call graph, locking, refcount behavior, or externally
 * visible task identity effects without reopening the lifecycle gate.
 */
void sched_exec_task_reset(struct task_struct *p)
{
	p->sched_exec = (struct sched_exec_task) {
		.domain_id = SCHED_EXEC_DEFAULT_DOMAIN_ID,
		.domain_epoch = SCHED_EXEC_DEFAULT_DOMAIN_EPOCH,
	};
}

void sched_exec_task_prepare_fork(struct task_struct *p)
{
	p->sched_exec = (struct sched_exec_task) {
		.domain_id = SCHED_EXEC_DEFAULT_DOMAIN_ID,
		.domain_epoch = SCHED_EXEC_DEFAULT_DOMAIN_EPOCH,
		.task_generation = sched_exec_generation_next(0),
	};
}

void sched_exec_task_commit_exec(struct task_struct *p)
{
	p->sched_exec.exec_generation =
		sched_exec_generation_next(p->sched_exec.exec_generation);
}

void sched_exec_task_exit(struct task_struct *p)
{
	p->sched_exec.flags |= SCHED_EXEC_TASK_F_EXITING;
}
