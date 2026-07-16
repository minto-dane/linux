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

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE
#include <linux/cpumask.h>
#include <linux/refcount.h>
#include <linux/stddef.h>
#include <linux/workqueue.h>
#include <linux/xarray.h>

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_KUNIT_TEST
#include <kunit/test.h>

#include <linux/completion.h>
#include <linux/kthread.h>
#include <linux/rcupdate.h>

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_MEASURE_KUNIT_TEST
#include <linux/sched/clock.h>
#include <linux/sort.h>
#endif
#endif

#include "sched.h"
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

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE
/*
 * P5A-R3 E2 private layout candidate.
 *
 * This block is build-only measurement material. Nothing constructs these
 * objects or makes them reachable from the scheduler. In particular, the
 * bucket key is a Linux-local projection label and is not authority.
 */
#define SCHED_EXEC_BUCKET_B_MAX	64

enum sched_exec_bucket_state {
	SCHED_EXEC_BUCKET_FRESH,
	SCHED_EXEC_BUCKET_STALE,
	SCHED_EXEC_BUCKET_BLOCKED,
	SCHED_EXEC_BUCKET_RETIRING,
};

struct sched_exec_bucket_key {
	sched_exec_domain_id_t		domain_id;
	sched_exec_epoch_t		domain_epoch;
	u64				sched_context_id;
	u64				budget_root_id;
	sched_exec_generation_t		grant_generation_class;
	sched_exec_generation_t		memory_view_generation;
	u64				placement_class;
	u64				selector_generation;
};

struct sched_exec_bucket {
	struct sched_exec_bucket_key	key;
	raw_spinlock_t			membership_lock;
	refcount_t			refs;
	u32				state;
	u32				flags;
	u64				generation;
	cpumask_var_t			active_rqs;
	struct xarray			projections;
	struct rcu_head			rcu;
};

struct sched_exec_bucket_rq_projection {
	struct cfs_rq			inner_cfs_rq;
	struct sched_entity		outer_entity;
	struct work_struct		work;
	struct sched_exec_bucket	*bucket;
	u64				observed_generation;
	u64				desired_generation;
	refcount_t			refs;
	u32				contributions;
	u32				cpu;
	u8				state;
	u8				work_owned;
	u16				reserved;
};

struct sched_exec_bucket_rq_state {
	struct cfs_rq			outer_cfs_rq;
	u64				selector_generation;
	u32				active_projections;
	u8				initialized;
	u8				accepting;
	u16				reserved;
};

/*
 * The arrays encode values in ELF symbol sizes for validation. They are not
 * exported and have no runtime readers or relocations.
 */
#define SCHED_EXEC_BUCKET_OFFSET_PROBE(name, type, field) \
	char name##_offset_plus_one[offsetof(type, field) + 1]

#define SCHED_EXEC_BUCKET_SIZE_PROBE(name, expr) \
	char name##_size[sizeof(expr)]

#define SCHED_EXEC_BUCKET_VALUE_PROBE(name, value) \
	char name##_value[(value)]

#define SCHED_EXEC_BUCKET_PROJECTION_ALIGNMENT \
	__alignof__(struct sched_exec_bucket_rq_projection)

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_key,
			     struct sched_exec_bucket_key);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_domain_id,
			       struct sched_exec_bucket_key, domain_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_domain_epoch,
			       struct sched_exec_bucket_key, domain_epoch);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_sched_context_id,
			       struct sched_exec_bucket_key, sched_context_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_budget_root_id,
			       struct sched_exec_bucket_key, budget_root_id);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_grant_generation_class,
			       struct sched_exec_bucket_key,
			       grant_generation_class);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_memory_view_generation,
			       struct sched_exec_bucket_key,
			       memory_view_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_placement_class,
			       struct sched_exec_bucket_key, placement_class);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_key_selector_generation,
			       struct sched_exec_bucket_key,
			       selector_generation);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_bucket,
			     struct sched_exec_bucket);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_key,
			       struct sched_exec_bucket, key);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_membership_lock,
			       struct sched_exec_bucket, membership_lock);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_refs,
			       struct sched_exec_bucket, refs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_state,
			       struct sched_exec_bucket, state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_flags,
			       struct sched_exec_bucket, flags);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_generation,
			       struct sched_exec_bucket, generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_active_rqs,
			       struct sched_exec_bucket, active_rqs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_projections,
			       struct sched_exec_bucket, projections);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_bucket_rcu,
			       struct sched_exec_bucket, rcu);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_projection,
			     struct sched_exec_bucket_rq_projection);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_inner_cfs_rq,
			       struct sched_exec_bucket_rq_projection,
			       inner_cfs_rq);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_outer_entity,
			       struct sched_exec_bucket_rq_projection,
			       outer_entity);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_work,
			       struct sched_exec_bucket_rq_projection, work);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_bucket,
			       struct sched_exec_bucket_rq_projection, bucket);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_observed_generation,
			       struct sched_exec_bucket_rq_projection,
			       observed_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_desired_generation,
			       struct sched_exec_bucket_rq_projection,
			       desired_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_refs,
			       struct sched_exec_bucket_rq_projection, refs);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_contributions,
			       struct sched_exec_bucket_rq_projection,
			       contributions);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_cpu,
			       struct sched_exec_bucket_rq_projection, cpu);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_state,
			       struct sched_exec_bucket_rq_projection, state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_projection_work_owned,
			       struct sched_exec_bucket_rq_projection,
			       work_owned);

SCHED_EXEC_BUCKET_SIZE_PROBE(sched_exec_bl_rq_state,
			     struct sched_exec_bucket_rq_state);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_outer_cfs_rq,
			       struct sched_exec_bucket_rq_state,
			       outer_cfs_rq);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_selector_generation,
			       struct sched_exec_bucket_rq_state,
			       selector_generation);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_active_projections,
			       struct sched_exec_bucket_rq_state,
			       active_projections);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_initialized,
			       struct sched_exec_bucket_rq_state, initialized);
SCHED_EXEC_BUCKET_OFFSET_PROBE(sched_exec_bl_rq_state_accepting,
			       struct sched_exec_bucket_rq_state, accepting);

SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_b_max,
			      SCHED_EXEC_BUCKET_B_MAX);
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_key_alignment,
			      __alignof__(struct sched_exec_bucket_key));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_bucket_alignment,
			      __alignof__(struct sched_exec_bucket));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_projection_alignment,
			      SCHED_EXEC_BUCKET_PROJECTION_ALIGNMENT);
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_rq_state_alignment,
			      __alignof__(struct sched_exec_bucket_rq_state));
SCHED_EXEC_BUCKET_VALUE_PROBE(sched_exec_bl_worst_private_bytes_per_rq,
			      SCHED_EXEC_BUCKET_B_MAX *
			      sizeof(struct sched_exec_bucket_rq_projection) +
			      sizeof(struct sched_exec_bucket_rq_state));
#endif /* CONFIG_SCHED_EXEC_LEASE_BUCKET_LAYOUT_PROBE */

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_KUNIT_TEST
/*
 * Disposable E3 concurrency prototype. All objects below are synthetic test
 * control state; no ordinary scheduler path can reach this block.
 */
#define SCHED_EXEC_BUCKET_TEST_MAX_RQS 2
#define SCHED_EXEC_BUCKET_TEST_MAX_BUCKETS 65
#define SCHED_EXEC_BUCKET_TEST_TIMEOUT (5 * HZ)
#define SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS 1024

enum sched_exec_bucket_test_alloc_site {
	SCHED_EXEC_BUCKET_TEST_ALLOC_NONE,
	SCHED_EXEC_BUCKET_TEST_ALLOC_WORKQUEUE_CREATE,
	SCHED_EXEC_BUCKET_TEST_ALLOC_BUCKET_CONTROL,
	SCHED_EXEC_BUCKET_TEST_ALLOC_ACTIVE_RQ_CPUMASK,
	SCHED_EXEC_BUCKET_TEST_ALLOC_RQ_STATE,
	SCHED_EXEC_BUCKET_TEST_ALLOC_PROJECTION,
	SCHED_EXEC_BUCKET_TEST_ALLOC_XARRAY_RESERVE,
};

enum sched_exec_bucket_test_contribution_class {
	SCHED_EXEC_BUCKET_TEST_QUEUED,
	SCHED_EXEC_BUCKET_TEST_DELAYED,
	SCHED_EXEC_BUCKET_TEST_CURRENT,
	SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS,
};

struct sched_exec_bucket_test_env;
struct sched_exec_bucket_test_bucket;

struct sched_exec_bucket_test_rq {
	struct sched_exec_bucket_rq_state layout;
	raw_spinlock_t lock;
	unsigned int id;
	unsigned int slots;
};

struct sched_exec_bucket_test_proj {
	struct sched_exec_bucket_rq_projection layout;
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	u32 contribution[SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS];
	u32 task_refs;
	u32 contribution_refs;
	u32 worker_starts;
	bool pending;
	bool running;
	bool requeue_required;
	bool gate_at_entry;
	bool gate_before_settle;
	struct completion worker_entered;
	struct completion worker_release;
	struct completion worker_before_settle;
	struct completion worker_settle_release;
};

struct sched_exec_bucket_test_bucket {
	struct sched_exec_bucket layout;
	struct sched_exec_bucket_test_env *environment;
	unsigned int id;
	unsigned int environment_index;
	bool published;
	bool hold_retire_after_block;
	bool rcu_callback_seen;
	struct completion retire_blocked;
	struct completion retire_release;
	struct completion retire_cancel_started;
	struct completion retire_before_grace;
	struct completion rcu_done;
};

struct sched_exec_bucket_test_env {
	struct workqueue_struct *workqueue;
	struct sched_exec_bucket_test_rq *rq[SCHED_EXEC_BUCKET_TEST_MAX_RQS];
	struct sched_exec_bucket_test_bucket
		*buckets[SCHED_EXEC_BUCKET_TEST_MAX_BUCKETS];
	struct sched_exec_bucket_test_bucket __rcu *registry;
	enum sched_exec_bucket_test_alloc_site fail_site;
	bool fail_consumed;
	u32 queue_false_pending;
	u32 queue_false_running;
	u32 cancel_pending;
	u32 cancel_running;
	u32 cancel_requeued;
	u32 protocol_errors;
	u32 rcu_callbacks;
};

struct sched_exec_bucket_test_gate_work {
	struct work_struct work;
	struct completion entered;
	struct completion release;
	struct completion done;
	bool timed_out;
};

struct sched_exec_bucket_test_retire_thread {
	struct sched_exec_bucket_test_bucket *bucket;
	struct completion done;
	int result;
};

struct sched_exec_bucket_test_reader_thread {
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_bucket *seen;
	struct completion entered;
	struct completion done;
	atomic_t release;
};

enum sched_exec_bucket_test_control_action {
	SCHED_EXEC_BUCKET_TEST_CONTROL_ONLINE,
	SCHED_EXEC_BUCKET_TEST_CONTROL_OFFLINE,
	SCHED_EXEC_BUCKET_TEST_CONTROL_PUBLISH,
};

struct sched_exec_bucket_test_control {
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_bucket *bucket;
	enum sched_exec_bucket_test_control_action action;
	unsigned int rq_id;
	struct completion entered;
	struct completion release;
	struct completion done;
	int result;
};

/* Plain oracle records intentionally contain none of the E2 private types. */
struct sched_exec_bucket_test_oracle {
	u64 generation;
	u32 bucket_state;
	u32 bucket_refs;
	u32 rq_slots;
	u32 rq_active_projections;
	bool rq_initialized;
	bool rq_accepting;
	bool projection_present;
	u32 queued;
	u32 delayed;
	u32 current_contributions;
	u32 tasks;
	u32 contribution_refs;
	u32 projection_refs;
	u64 desired_generation;
	u64 observed_generation;
	bool active_bit;
	bool work_owned;
	bool pending;
	bool running;
	bool requeue_required;
};

static bool sched_exec_bucket_test_fail(struct sched_exec_bucket_test_env *environment,
					enum sched_exec_bucket_test_alloc_site site)
{
	if (environment->fail_site != site || environment->fail_consumed)
		return false;

	environment->fail_consumed = true;
	return true;
}

static bool sched_exec_bucket_test_wait(struct completion *completion)
{
	return wait_for_completion_timeout(completion,
					   SCHED_EXEC_BUCKET_TEST_TIMEOUT) != 0;
}

static unsigned int
sched_exec_bucket_test_total(const struct sched_exec_bucket_test_proj *p)
{
	return p->contribution[SCHED_EXEC_BUCKET_TEST_QUEUED] +
	       p->contribution[SCHED_EXEC_BUCKET_TEST_DELAYED] +
	       p->contribution[SCHED_EXEC_BUCKET_TEST_CURRENT];
}

static void sched_exec_bucket_test_proj_worker(struct work_struct *work);
static int
sched_exec_bucket_test_retire(struct sched_exec_bucket_test_bucket *bucket);

static int sched_exec_bucket_test_env_open(struct sched_exec_bucket_test_env *environment,
					   enum sched_exec_bucket_test_alloc_site fail_site)
{
	memset(environment, 0, sizeof(*environment));
	environment->fail_site = fail_site;
	if (sched_exec_bucket_test_fail(environment, SCHED_EXEC_BUCKET_TEST_ALLOC_WORKQUEUE_CREATE))
		return -ENOMEM;

	environment->workqueue =
		alloc_workqueue("sched_exec_bucket_kunit_wq",
				WQ_UNBOUND | WQ_HIGHPRI | WQ_MEM_RECLAIM, 1);
	if (!environment->workqueue)
		return -ENOMEM;

	return 0;
}

static void sched_exec_bucket_test_env_close(void *data)
{
	struct sched_exec_bucket_test_env *environment = data;
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++)
		if (environment->buckets[i])
			sched_exec_bucket_test_retire(environment->buckets[i]);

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

static struct sched_exec_bucket_test_env *
sched_exec_bucket_test_env_create(struct kunit *test,
				  enum sched_exec_bucket_test_alloc_site fail_site,
	int *result)
{
	struct sched_exec_bucket_test_env *environment;

	environment = kunit_kzalloc(test, sizeof(*environment), GFP_KERNEL);
	if (!environment) {
		*result = -ENOMEM;
		return NULL;
	}

	*result =
		sched_exec_bucket_test_env_open(environment, fail_site);
	if (kunit_add_action_or_reset(test,
				      sched_exec_bucket_test_env_close,
				      environment)) {
		*result = -ENOMEM;
		return NULL;
	}

	return environment;
}

static struct sched_exec_bucket_test_env *
sched_exec_bucket_test_env_create_default(struct kunit *test, int *result)
{
	return sched_exec_bucket_test_env_create(test,
		SCHED_EXEC_BUCKET_TEST_ALLOC_NONE, result);
}

static int
sched_exec_bucket_test_rq_online(struct sched_exec_bucket_test_env *environment,
				 unsigned int id)
{
	struct sched_exec_bucket_test_rq *rq;

	if (id >= ARRAY_SIZE(environment->rq))
		return -EINVAL;
	if (environment->rq[id]) {
		raw_spin_lock(&environment->rq[id]->lock);
		environment->rq[id]->layout.accepting = 1;
		raw_spin_unlock(&environment->rq[id]->lock);
		return 0;
	}
	if (sched_exec_bucket_test_fail(environment, SCHED_EXEC_BUCKET_TEST_ALLOC_RQ_STATE))
		return -ENOMEM;

	rq = kzalloc_obj(*rq, GFP_KERNEL);
	if (!rq)
		return -ENOMEM;
	raw_spin_lock_init(&rq->lock);
	rq->id = id;
	rq->layout.initialized = 1;
	/* accepting is published only after every private field is initialized. */
	raw_spin_lock(&rq->lock);
	rq->layout.accepting = 1;
	raw_spin_unlock(&rq->lock);
	environment->rq[id] = rq;
	return 0;
}

static int
sched_exec_bucket_test_bucket_create(struct sched_exec_bucket_test_env *environment,
				     unsigned int id,
	struct sched_exec_bucket_test_bucket **result)
{
	struct sched_exec_bucket_test_bucket *bucket;
	unsigned int i;

	*result = NULL;
	if (sched_exec_bucket_test_fail(environment, SCHED_EXEC_BUCKET_TEST_ALLOC_BUCKET_CONTROL))
		return -ENOMEM;

	bucket = kzalloc_obj(*bucket, GFP_KERNEL);
	if (!bucket)
		return -ENOMEM;
	bucket->environment = environment;
	bucket->id = id;
	raw_spin_lock_init(&bucket->layout.membership_lock);
	refcount_set(&bucket->layout.refs, 1);
	bucket->layout.state = SCHED_EXEC_BUCKET_STALE;
	bucket->layout.generation = 1;
	xa_init(&bucket->layout.projections);
	init_completion(&bucket->retire_blocked);
	init_completion(&bucket->retire_release);
	init_completion(&bucket->retire_cancel_started);
	init_completion(&bucket->retire_before_grace);
	init_completion(&bucket->rcu_done);

	if (sched_exec_bucket_test_fail(environment,
					SCHED_EXEC_BUCKET_TEST_ALLOC_ACTIVE_RQ_CPUMASK) ||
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

static struct sched_exec_bucket_test_proj *
sched_exec_bucket_test_lookup(struct sched_exec_bucket_test_bucket *bucket, unsigned int rq_id)
{
	return xa_load(&bucket->layout.projections, rq_id);
}

static int sched_exec_bucket_test_prepare(struct sched_exec_bucket_test_env *environment,
					  struct sched_exec_bucket_test_bucket *bucket,
	struct sched_exec_bucket_test_rq *rq,
	struct sched_exec_bucket_test_proj **result)
{
	struct sched_exec_bucket_test_proj *projection;
	void *old;
	int ret;

	*result = NULL;
	if (sched_exec_bucket_test_fail(environment, SCHED_EXEC_BUCKET_TEST_ALLOC_PROJECTION))
		return -ENOMEM;
	projection = kzalloc_obj(*projection, GFP_KERNEL);
	if (!projection)
		return -ENOMEM;

	projection->environment = environment;
	projection->bucket = bucket;
	projection->rq = rq;
	projection->layout.bucket = &bucket->layout;
	projection->layout.cpu = rq->id;
	projection->layout.state = SCHED_EXEC_BUCKET_STALE;
	refcount_set(&projection->layout.refs, 1);
	INIT_WORK(&projection->layout.work,
		  sched_exec_bucket_test_proj_worker);
	init_completion(&projection->worker_entered);
	init_completion(&projection->worker_release);
	init_completion(&projection->worker_before_settle);
	init_completion(&projection->worker_settle_release);

	if (sched_exec_bucket_test_fail(environment, SCHED_EXEC_BUCKET_TEST_ALLOC_XARRAY_RESERVE)) {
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

	raw_spin_lock(&rq->lock);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!rq->layout.accepting) {
		ret = -ESHUTDOWN;
		goto unlock_erase;
	}
	if (rq->slots >= SCHED_EXEC_BUCKET_B_MAX) {
		ret = -ENOSPC;
		goto unlock_erase;
	}
	if (sched_exec_bucket_test_lookup(bucket, rq->id) != projection) {
		ret = -EEXIST;
		goto unlock_erase;
	}

	rq->slots++;
	*result = projection;
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);
	return 0;

unlock_erase:
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);
	if (sched_exec_bucket_test_lookup(bucket, rq->id) == projection)
		xa_erase(&bucket->layout.projections, rq->id);
	kfree(projection);
	return ret;
}

static bool sched_exec_bucket_test_arm_work_locked(struct sched_exec_bucket_test_proj *projection)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;

	lockdep_assert_held(&bucket->layout.membership_lock);
	if (!sched_exec_bucket_test_total(projection) ||
	    !READ_ONCE(projection->rq->layout.accepting) ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_BLOCKED ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING ||
	    projection->layout.observed_generation ==
		    projection->layout.desired_generation)
		return false;
	if (projection->layout.work_owned)
		return true;

	refcount_inc(&projection->layout.refs);
	projection->layout.work_owned = 1;
	projection->pending = true;
	return true;
}

static void
sched_exec_bucket_test_note_queue(struct sched_exec_bucket_test_proj *projection,
				  bool queued, u32 worker_starts)
{
	struct sched_exec_bucket_test_env *environment =
		projection->environment;
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;

	raw_spin_lock(&bucket->layout.membership_lock);
	if (queued) {
		if (!projection->layout.work_owned)
			environment->protocol_errors++;
		else if (projection->worker_starts == worker_starts)
			projection->pending = true;
	} else if (!projection->layout.work_owned) {
		environment->protocol_errors++;
	} else if (projection->running) {
		environment->queue_false_running++;
	} else if (projection->pending) {
		environment->queue_false_pending++;
	} else {
		environment->protocol_errors++;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
}

static void sched_exec_bucket_test_queue(struct sched_exec_bucket_test_proj *projection)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	u32 worker_starts;
	bool queued;

	raw_spin_lock(&bucket->layout.membership_lock);
	worker_starts = projection->worker_starts;
	raw_spin_unlock(&bucket->layout.membership_lock);
	queued = queue_work(projection->environment->workqueue,
			    &projection->layout.work);
	sched_exec_bucket_test_note_queue(projection, queued, worker_starts);
}

static bool
sched_exec_bucket_test_update_one_locked(struct sched_exec_bucket_test_proj *projection,
					 u64 target_generation)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	struct sched_exec_bucket_test_rq *rq = projection->rq;

	lockdep_assert_held(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_BLOCKED ||
	    !READ_ONCE(rq->layout.accepting)) {
		projection->layout.state = SCHED_EXEC_BUCKET_BLOCKED;
		return false;
	}

	if (target_generation != bucket->layout.generation ||
	    target_generation != projection->layout.desired_generation) {
		projection->layout.state = SCHED_EXEC_BUCKET_STALE;
		return false;
	}

	projection->layout.observed_generation = target_generation;
	projection->layout.state = SCHED_EXEC_BUCKET_FRESH;
	return true;
}

static int sched_exec_bucket_test_add(struct sched_exec_bucket_test_proj *projection,
				      enum sched_exec_bucket_test_contribution_class class)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	struct sched_exec_bucket_test_rq *rq = projection->rq;
	bool queue = false;
	unsigned int old_total;

	if (class >= SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS)
		return -EINVAL;

	raw_spin_lock(&rq->lock);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!rq->layout.accepting ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_BLOCKED ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock(&rq->lock);
		return -ESHUTDOWN;
	}

	old_total = sched_exec_bucket_test_total(projection);
	projection->contribution[class]++;
	projection->layout.contributions++;
	projection->task_refs++;
	projection->contribution_refs++;
	refcount_inc(&bucket->layout.refs);
	refcount_inc(&projection->layout.refs);
	refcount_inc(&projection->layout.refs);
	if (!old_total) {
		cpumask_set_cpu(rq->id, bucket->layout.active_rqs);
		rq->layout.active_projections++;
	}
	projection->layout.desired_generation = bucket->layout.generation;
	queue = sched_exec_bucket_test_arm_work_locked(projection);
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);

	if (queue)
		sched_exec_bucket_test_queue(projection);
	return 0;
}

static int sched_exec_bucket_test_remove(struct sched_exec_bucket_test_proj *projection,
					 enum sched_exec_bucket_test_contribution_class class)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	struct sched_exec_bucket_test_rq *rq = projection->rq;

	if (class >= SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS)
		return -EINVAL;

	raw_spin_lock(&rq->lock);
	raw_spin_lock(&bucket->layout.membership_lock);
	if (!projection->contribution[class]) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock(&rq->lock);
		return -ENOENT;
	}

	projection->contribution[class]--;
	projection->layout.contributions--;
	projection->task_refs--;
	projection->contribution_refs--;
	refcount_dec(&bucket->layout.refs);
	refcount_dec(&projection->layout.refs);
	refcount_dec(&projection->layout.refs);
	if (!sched_exec_bucket_test_total(projection)) {
		cpumask_clear_cpu(rq->id, bucket->layout.active_rqs);
		rq->layout.active_projections--;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);
	return 0;
}

static void sched_exec_bucket_test_mark_fresh_locked(struct sched_exec_bucket_test_bucket *bucket)
{
	struct sched_exec_bucket_test_proj *projection;
	unsigned long index;

	lockdep_assert_held(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_BUCKET_BLOCKED ||
	    bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING)
		return;

	xa_for_each(&bucket->layout.projections, index, projection) {
		if (!sched_exec_bucket_test_total(projection))
			continue;
		if (projection->layout.observed_generation !=
		    projection->layout.desired_generation) {
			bucket->layout.state = SCHED_EXEC_BUCKET_STALE;
			return;
		}
	}
	bucket->layout.state = SCHED_EXEC_BUCKET_FRESH;
}

static int
sched_exec_bucket_test_publish(struct sched_exec_bucket_test_bucket *bucket)
{
	struct sched_exec_bucket_test_proj
		*queue[SCHED_EXEC_BUCKET_TEST_MAX_RQS] = {};
	cpumask_t snapshot;
	unsigned int cpu, nr_queue = 0;

	raw_spin_lock(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		return -ESHUTDOWN;
	}
	if (bucket->layout.generation >= U64_MAX - 1) {
		bucket->layout.generation = U64_MAX;
		bucket->layout.state = SCHED_EXEC_BUCKET_BLOCKED;
		raw_spin_unlock(&bucket->layout.membership_lock);
		return -EOVERFLOW;
	}

	bucket->layout.generation++;
	bucket->layout.state = SCHED_EXEC_BUCKET_STALE;
	cpumask_copy(&snapshot, bucket->layout.active_rqs);
	for (cpu = 0; cpu < ARRAY_SIZE(queue); cpu++) {
		struct sched_exec_bucket_test_proj *projection;

		if (!cpumask_test_cpu(cpu, &snapshot))
			continue;
		projection =
			sched_exec_bucket_test_lookup(bucket, cpu);
		if (!projection) {
			bucket->environment->protocol_errors++;
			continue;
		}
		projection->layout.desired_generation =
			bucket->layout.generation;
		if (sched_exec_bucket_test_arm_work_locked(projection))
			queue[nr_queue++] = projection;
	}
	if (!nr_queue)
		sched_exec_bucket_test_mark_fresh_locked(bucket);
	raw_spin_unlock(&bucket->layout.membership_lock);

	for (cpu = 0; cpu < nr_queue; cpu++)
		sched_exec_bucket_test_queue(queue[cpu]);
	return 0;
}

static void sched_exec_bucket_test_proj_worker(struct work_struct *work)
{
	struct sched_exec_bucket_test_proj *projection =
		container_of(work, struct sched_exec_bucket_test_proj,
			     layout.work);
	struct sched_exec_bucket_test_env *environment =
		projection->environment;
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	struct sched_exec_bucket_test_rq *rq = projection->rq;
	bool requeue = false;
	u64 target_generation;

	raw_spin_lock(&bucket->layout.membership_lock);
	projection->pending = false;
	projection->running = true;
	projection->worker_starts++;
	target_generation = projection->layout.desired_generation;
	raw_spin_unlock(&bucket->layout.membership_lock);

	if (READ_ONCE(projection->gate_at_entry)) {
		complete(&projection->worker_entered);
		if (!sched_exec_bucket_test_wait(&projection->worker_release))
			environment->protocol_errors++;
		WRITE_ONCE(projection->gate_at_entry, false);
	}

	raw_spin_lock(&rq->lock);
	raw_spin_lock(&bucket->layout.membership_lock);
	sched_exec_bucket_test_update_one_locked(projection,
						 target_generation);
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);

	if (READ_ONCE(projection->gate_before_settle)) {
		complete(&projection->worker_before_settle);
		if (!sched_exec_bucket_test_wait(&projection->worker_settle_release))
			environment->protocol_errors++;
		WRITE_ONCE(projection->gate_before_settle, false);
	}

	raw_spin_lock(&bucket->layout.membership_lock);
	projection->running = false;
	if (projection->pending) {
		projection->requeue_required = false;
	} else if (projection->layout.desired_generation != target_generation &&
	    sched_exec_bucket_test_total(projection) &&
	    READ_ONCE(rq->layout.accepting) &&
	    bucket->layout.state != SCHED_EXEC_BUCKET_RETIRING &&
	    bucket->layout.state != SCHED_EXEC_BUCKET_BLOCKED) {
		projection->pending = true;
		projection->requeue_required = true;
		requeue = true;
	} else {
		projection->requeue_required = false;
		projection->layout.work_owned = 0;
		refcount_dec(&projection->layout.refs);
	}
	sched_exec_bucket_test_mark_fresh_locked(bucket);
	raw_spin_unlock(&bucket->layout.membership_lock);

	if (requeue) {
		bool queued;

		queued = queue_work(environment->workqueue,
				    &projection->layout.work);
		if (queued) {
			raw_spin_lock(&bucket->layout.membership_lock);
			projection->requeue_required = false;
			raw_spin_unlock(&bucket->layout.membership_lock);
		} else {
			sched_exec_bucket_test_note_queue(projection, false, 0);
		}
	}
}

static void
sched_exec_bucket_test_settle_one_locked(struct sched_exec_bucket_test_proj *projection)
{
	struct sched_exec_bucket_test_bucket *bucket = projection->bucket;
	struct sched_exec_bucket_test_rq *rq = projection->rq;
	unsigned int class;

	lockdep_assert_held(&bucket->layout.membership_lock);
	for (class = 0; class < SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS;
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
		rq->layout.active_projections--;
	}
}

static void sched_exec_bucket_test_settle_locked(struct sched_exec_bucket_test_proj *projection)
{
	lockdep_assert_held(&projection->rq->lock);
	sched_exec_bucket_test_settle_one_locked(projection);
}

static int
sched_exec_bucket_test_rq_offline(struct sched_exec_bucket_test_env *environment,
				  unsigned int id)
{
	struct sched_exec_bucket_test_rq *rq;
	unsigned int i, visits = 0;

	if (id >= ARRAY_SIZE(environment->rq) || !environment->rq[id])
		return -ENOENT;
	rq = environment->rq[id];
	raw_spin_lock(&rq->lock);
	rq->layout.accepting = 0;
	raw_spin_unlock(&rq->lock);

	for (i = 0; i < ARRAY_SIZE(environment->buckets); i++) {
		struct sched_exec_bucket_test_bucket *bucket =
			environment->buckets[i];
		struct sched_exec_bucket_test_proj *projection;

		if (!bucket)
			continue;
		projection = sched_exec_bucket_test_lookup(bucket, id);
		if (!projection)
			continue;
		visits++;
		raw_spin_lock(&rq->lock);
		raw_spin_lock(&bucket->layout.membership_lock);
		sched_exec_bucket_test_settle_locked(projection);
		projection->layout.state = SCHED_EXEC_BUCKET_BLOCKED;
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock(&rq->lock);
	}

	return visits <= SCHED_EXEC_BUCKET_B_MAX ? 0 : -E2BIG;
}

static void sched_exec_bucket_test_rcu_callback(struct rcu_head *head)
{
	struct sched_exec_bucket_test_bucket *bucket =
		container_of(head, struct sched_exec_bucket_test_bucket, layout.rcu);

	bucket->rcu_callback_seen = true;
	bucket->environment->rcu_callbacks++;
	complete(&bucket->rcu_done);
}

static int sched_exec_bucket_test_registry_publish(struct sched_exec_bucket_test_env *environment,
						   struct sched_exec_bucket_test_bucket *bucket)
{
	if (rcu_access_pointer(environment->registry))
		return -EBUSY;
	bucket->published = true;
	rcu_assign_pointer(environment->registry, bucket);
	return 0;
}

static int
sched_exec_bucket_test_retire(struct sched_exec_bucket_test_bucket *bucket)
{
	struct sched_exec_bucket_test_env *environment =
		bucket->environment;
	struct sched_exec_bucket_test_proj
		*projection[SCHED_EXEC_BUCKET_TEST_MAX_RQS] = {};
	bool was_published;
	unsigned int cpu;

	raw_spin_lock(&bucket->layout.membership_lock);
	if (bucket->layout.state == SCHED_EXEC_BUCKET_RETIRING) {
		raw_spin_unlock(&bucket->layout.membership_lock);
		return -EALREADY;
	}
	bucket->layout.state = SCHED_EXEC_BUCKET_RETIRING;
	was_published = bucket->published;
	if (was_published) {
		rcu_assign_pointer(environment->registry, NULL);
		bucket->published = false;
	}
	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++)
		projection[cpu] =
			sched_exec_bucket_test_lookup(bucket, cpu);
	raw_spin_unlock(&bucket->layout.membership_lock);
	complete(&bucket->retire_blocked);

	if (READ_ONCE(bucket->hold_retire_after_block)) {
		if (!sched_exec_bucket_test_wait(&bucket->retire_release))
			environment->protocol_errors++;
		WRITE_ONCE(bucket->hold_retire_after_block, false);
	}

	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++) {
		struct sched_exec_bucket_test_proj *p = projection[cpu];
		struct sched_exec_bucket_test_rq *rq;

		if (!p)
			continue;
		rq = p->rq;
		raw_spin_lock(&rq->lock);
		raw_spin_lock(&bucket->layout.membership_lock);
		sched_exec_bucket_test_settle_locked(p);
		p->layout.state = SCHED_EXEC_BUCKET_RETIRING;
		if (p->pending)
			environment->cancel_pending++;
		if (p->running)
			environment->cancel_running++;
		if (p->requeue_required ||
		    (p->running && p->layout.desired_generation !=
					   p->layout.observed_generation))
			environment->cancel_requeued++;
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock(&rq->lock);
	}
	complete(&bucket->retire_cancel_started);

	/* cancel_work_sync() is deliberately outside every test lock. */
	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++)
		if (projection[cpu])
			cancel_work_sync(&projection[cpu]->layout.work);

	for (cpu = 0; cpu < ARRAY_SIZE(projection); cpu++) {
		struct sched_exec_bucket_test_proj *p = projection[cpu];
		struct sched_exec_bucket_test_rq *rq;

		if (!p)
			continue;
		rq = p->rq;
		raw_spin_lock(&rq->lock);
		raw_spin_lock(&bucket->layout.membership_lock);
		p->pending = false;
		p->running = false;
		p->requeue_required = false;
		if (p->layout.work_owned) {
			p->layout.work_owned = 0;
			refcount_dec(&p->layout.refs);
		}
		if (refcount_read(&p->layout.refs) != 1)
			environment->protocol_errors++;
		rq->slots--;
		raw_spin_unlock(&bucket->layout.membership_lock);
		raw_spin_unlock(&rq->lock);
		xa_erase(&bucket->layout.projections, rq->id);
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
			 sched_exec_bucket_test_rcu_callback);
		if (!sched_exec_bucket_test_wait(&bucket->rcu_done)) {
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

static void sched_exec_bucket_test_gate_worker(struct work_struct *work)
{
	struct sched_exec_bucket_test_gate_work *gate =
		container_of(work, struct sched_exec_bucket_test_gate_work, work);

	complete(&gate->entered);
	if (!sched_exec_bucket_test_wait(&gate->release))
		gate->timed_out = true;
	complete(&gate->done);
}

static void sched_exec_bucket_test_gate_cancel(void *data)
{
	struct sched_exec_bucket_test_gate_work *gate = data;

	cancel_work_sync(&gate->work);
}

static struct sched_exec_bucket_test_gate_work *
sched_exec_bucket_test_gate_create(struct kunit *test)
{
	struct sched_exec_bucket_test_gate_work *gate;

	gate = kunit_kzalloc(test, sizeof(*gate), GFP_KERNEL);
	if (!gate)
		return NULL;
	INIT_WORK(&gate->work, sched_exec_bucket_test_gate_worker);
	init_completion(&gate->entered);
	init_completion(&gate->release);
	init_completion(&gate->done);
	if (kunit_add_action_or_reset(test, sched_exec_bucket_test_gate_cancel,
				      gate))
		return NULL;
	return gate;
}

static int sched_exec_bucket_test_retire_thread_fn(void *data)
{
	struct sched_exec_bucket_test_retire_thread *thread = data;

	thread->result = sched_exec_bucket_test_retire(thread->bucket);
	complete(&thread->done);
	return 0;
}

static int sched_exec_bucket_test_reader_thread_fn(void *data)
{
	struct sched_exec_bucket_test_reader_thread *thread = data;

	rcu_read_lock();
	thread->seen = rcu_dereference(thread->environment->registry);
	complete(&thread->entered);
	while (!atomic_read(&thread->release))
		cpu_relax();
	rcu_read_unlock();
	complete(&thread->done);
	return 0;
}

static int sched_exec_bucket_test_control_fn(void *data)
{
	struct sched_exec_bucket_test_control *thread = data;

	complete(&thread->entered);
	if (!sched_exec_bucket_test_wait(&thread->release)) {
		thread->result = -ETIMEDOUT;
		complete(&thread->done);
		return 0;
	}

	switch (thread->action) {
	case SCHED_EXEC_BUCKET_TEST_CONTROL_ONLINE:
		thread->result = sched_exec_bucket_test_rq_online(thread->environment,
								  thread->rq_id);
		break;
	case SCHED_EXEC_BUCKET_TEST_CONTROL_OFFLINE:
		thread->result = sched_exec_bucket_test_rq_offline(thread->environment,
								   thread->rq_id);
		break;
	case SCHED_EXEC_BUCKET_TEST_CONTROL_PUBLISH:
		thread->result = sched_exec_bucket_test_publish(thread->bucket);
		break;
	default:
		thread->result = -EINVAL;
		break;
	}
	complete(&thread->done);
	return 0;
}

static struct task_struct *
sched_exec_bucket_test_start_control(struct sched_exec_bucket_test_control *thread,
				     struct sched_exec_bucket_test_env *environment,
	struct sched_exec_bucket_test_bucket *bucket,
	enum sched_exec_bucket_test_control_action action, unsigned int rq_id)
{
	memset(thread, 0, sizeof(*thread));
	thread->environment = environment;
	thread->bucket = bucket;
	thread->action = action;
	thread->rq_id = rq_id;
	init_completion(&thread->entered);
	init_completion(&thread->release);
	init_completion(&thread->done);
	return kthread_run(sched_exec_bucket_test_control_fn, thread,
			   "sched_exec_bucket_control");
}

static struct sched_exec_bucket_test_oracle
sched_exec_bucket_test_oracle_snapshot(struct sched_exec_bucket_test_bucket *bucket,
				       struct sched_exec_bucket_test_rq *rq,
	struct sched_exec_bucket_test_proj *projection)
{
	struct sched_exec_bucket_test_oracle snapshot = {};

	raw_spin_lock(&rq->lock);
	raw_spin_lock(&bucket->layout.membership_lock);
	snapshot.generation = bucket->layout.generation;
	snapshot.bucket_state = bucket->layout.state;
	snapshot.bucket_refs = refcount_read(&bucket->layout.refs);
	snapshot.rq_slots = rq->slots;
	snapshot.rq_active_projections = rq->layout.active_projections;
	snapshot.rq_initialized = rq->layout.initialized;
	snapshot.rq_accepting = rq->layout.accepting;
	snapshot.projection_present =
		xa_load(&bucket->layout.projections, rq->id) == projection;
	if (projection) {
		snapshot.queued =
			projection->contribution[SCHED_EXEC_BUCKET_TEST_QUEUED];
		snapshot.delayed =
			projection->contribution[SCHED_EXEC_BUCKET_TEST_DELAYED];
		snapshot.current_contributions =
			projection->contribution[SCHED_EXEC_BUCKET_TEST_CURRENT];
		snapshot.tasks = projection->task_refs;
		snapshot.contribution_refs = projection->contribution_refs;
		snapshot.projection_refs =
			refcount_read(&projection->layout.refs);
		snapshot.desired_generation =
			projection->layout.desired_generation;
		snapshot.observed_generation =
			projection->layout.observed_generation;
		snapshot.active_bit =
			cpumask_test_cpu(rq->id, bucket->layout.active_rqs);
		snapshot.work_owned = projection->layout.work_owned;
		snapshot.pending = projection->pending;
		snapshot.running = projection->running;
		snapshot.requeue_required = projection->requeue_required;
	}
	raw_spin_unlock(&bucket->layout.membership_lock);
	raw_spin_unlock(&rq->lock);
	return snapshot;
}

static void
sched_exec_bucket_test_oracle_assert(struct kunit *test,
				     const struct sched_exec_bucket_test_oracle *expected,
	const struct sched_exec_bucket_test_oracle *actual)
{
	KUNIT_EXPECT_EQ(test, actual->generation, expected->generation);
	KUNIT_EXPECT_EQ(test, actual->bucket_state, expected->bucket_state);
	KUNIT_EXPECT_EQ(test, actual->bucket_refs, expected->bucket_refs);
	KUNIT_EXPECT_EQ(test, actual->rq_slots, expected->rq_slots);
	KUNIT_EXPECT_EQ(test, actual->rq_active_projections,
			expected->rq_active_projections);
	KUNIT_EXPECT_EQ(test, actual->rq_initialized, expected->rq_initialized);
	KUNIT_EXPECT_EQ(test, actual->rq_accepting, expected->rq_accepting);
	KUNIT_EXPECT_EQ(test, actual->projection_present,
			expected->projection_present);
	KUNIT_EXPECT_EQ(test, actual->queued, expected->queued);
	KUNIT_EXPECT_EQ(test, actual->delayed, expected->delayed);
	KUNIT_EXPECT_EQ(test, actual->current_contributions,
			expected->current_contributions);
	KUNIT_EXPECT_EQ(test, actual->tasks, expected->tasks);
	KUNIT_EXPECT_EQ(test, actual->contribution_refs,
			expected->contribution_refs);
	KUNIT_EXPECT_EQ(test, actual->projection_refs,
			expected->projection_refs);
	KUNIT_EXPECT_EQ(test, actual->desired_generation,
			expected->desired_generation);
	KUNIT_EXPECT_EQ(test, actual->observed_generation,
			expected->observed_generation);
	KUNIT_EXPECT_EQ(test, actual->active_bit, expected->active_bit);
	KUNIT_EXPECT_EQ(test, actual->work_owned, expected->work_owned);
	KUNIT_EXPECT_EQ(test, actual->pending, expected->pending);
	KUNIT_EXPECT_EQ(test, actual->running, expected->running);
	KUNIT_EXPECT_EQ(test, actual->requeue_required,
			expected->requeue_required);
}

static int sched_exec_bucket_test_setup_one(struct kunit *test,
					    struct sched_exec_bucket_test_env **environment_result,
	struct sched_exec_bucket_test_bucket **bucket_result,
	struct sched_exec_bucket_test_rq **rq_result,
	struct sched_exec_bucket_test_proj **projection_result)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_proj *projection;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	if (!environment || ret)
		return ret ?: -ENOMEM;
	ret = sched_exec_bucket_test_rq_online(environment, 0);
	if (ret)
		return ret;
	ret = sched_exec_bucket_test_bucket_create(environment, 1, &bucket);
	if (ret)
		return ret;
	ret = sched_exec_bucket_test_prepare(environment, bucket, environment->rq[0], &projection);
	if (ret)
		return ret;
	*environment_result = environment;
	*bucket_result = bucket;
	*rq_result = environment->rq[0];
	*projection_result = projection;
	return 0;
}

static void
sched_exec_bucket_test_bmax_0_1_63_64_and_65_reject(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	unsigned int i;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 0),
			0);
	KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 0U);

	for (i = 0; i < SCHED_EXEC_BUCKET_TEST_MAX_BUCKETS; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_bucket_test_bucket_create(environment, i, &bucket),
				0);
		ret = sched_exec_bucket_test_prepare(environment, bucket,
						     environment->rq[0], &projection);
		if (i < SCHED_EXEC_BUCKET_B_MAX) {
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
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_publish_empty_then_first_contribution(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_oracle expected = {
		.generation = 2,
		.bucket_state = SCHED_EXEC_BUCKET_FRESH,
		.bucket_refs = 2,
		.rq_slots = 1,
		.rq_active_projections = 1,
		.rq_initialized = true,
		.rq_accepting = true,
		.projection_present = true,
		.queued = 1,
		.tasks = 1,
		.contribution_refs = 1,
		.projection_refs = 3,
		.desired_generation = 2,
		.observed_generation = 2,
		.active_bit = true,
	};
	struct sched_exec_bucket_test_oracle actual;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	KUNIT_EXPECT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	flush_workqueue(environment->workqueue);
	actual = sched_exec_bucket_test_oracle_snapshot(bucket, rq, projection);
	sched_exec_bucket_test_oracle_assert(test, &expected, &actual);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_first_contribution_then_publish(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	KUNIT_EXPECT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 2ULL);
	KUNIT_EXPECT_EQ(test, bucket->layout.state, SCHED_EXEC_BUCKET_FRESH);
	KUNIT_EXPECT_FALSE(test, projection->layout.work_owned);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_rapid_republish_coalescing(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	unsigned int i;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	for (i = 0; i < SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS; i++)
		KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket),
				0);
	KUNIT_EXPECT_TRUE(test, projection->layout.work_owned);
	KUNIT_EXPECT_TRUE(test, projection->pending);
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, projection->layout.desired_generation,
			1ULL + SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation,
			projection->layout.desired_generation);
	KUNIT_EXPECT_GE(test, environment->queue_false_pending,
			SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_worker_clear_vs_republish(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	projection->gate_before_settle = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&projection->worker_before_settle));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	complete(&projection->worker_settle_release);
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 2ULL);
	KUNIT_EXPECT_FALSE(test, projection->layout.work_owned);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_queue_work_false_pending(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	KUNIT_EXPECT_GE(test, environment->queue_false_pending, 1U);
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_queue_work_false_running(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	projection->gate_at_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&projection->worker_entered));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	KUNIT_EXPECT_TRUE(test, projection->pending);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	KUNIT_EXPECT_GE(test, environment->queue_false_running, 1U);
	complete(&projection->worker_release);
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, projection->layout.observed_generation, 3ULL);
	KUNIT_EXPECT_FALSE(test, projection->layout.work_owned);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_generation_saturation_blocked(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	raw_spin_lock(&bucket->layout.membership_lock);
	bucket->layout.generation = U64_MAX - 1;
	raw_spin_unlock(&bucket->layout.membership_lock);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket),
			-EOVERFLOW);
	KUNIT_EXPECT_EQ(test, bucket->layout.generation, U64_MAX);
	KUNIT_EXPECT_EQ(test, bucket->layout.state, SCHED_EXEC_BUCKET_BLOCKED);
	KUNIT_EXPECT_FALSE(test, projection->layout.work_owned);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_queued_delayed_current_accounting(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_oracle expected = {
		.generation = 1,
		.bucket_state = SCHED_EXEC_BUCKET_STALE,
		.bucket_refs = 4,
		.rq_slots = 1,
		.rq_active_projections = 1,
		.rq_initialized = true,
		.rq_accepting = true,
		.projection_present = true,
		.queued = 1,
		.delayed = 1,
		.current_contributions = 1,
		.tasks = 3,
		.contribution_refs = 3,
		.projection_refs = 8,
		.desired_generation = 1,
		.active_bit = true,
		.work_owned = true,
		.pending = true,
	};
	struct sched_exec_bucket_test_oracle actual;
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	unsigned int class;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	for (class = 0; class < SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS;
	     class++)
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_add(projection, class),
				0);
	actual = sched_exec_bucket_test_oracle_snapshot(bucket, rq, projection);
	sched_exec_bucket_test_oracle_assert(test, &expected, &actual);
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));
	flush_workqueue(environment->workqueue);
	for (class = 0; class < SCHED_EXEC_BUCKET_TEST_NR_CONTRIBUTIONS;
	     class++)
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_remove(projection, class),
				0);
	KUNIT_EXPECT_EQ(test, projection->layout.contributions, 0U);
	KUNIT_EXPECT_FALSE(test,
			   cpumask_test_cpu(rq->id, bucket->layout.active_rqs));
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_zero_to_nonzero_active_bit(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_EXPECT_FALSE(test,
			   cpumask_test_cpu(rq->id, bucket->layout.active_rqs));
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_DELAYED),
			0);
	KUNIT_EXPECT_TRUE(test,
			  cpumask_test_cpu(rq->id, bucket->layout.active_rqs));
	KUNIT_EXPECT_EQ(test, rq->layout.active_projections, 1U);
	flush_workqueue(environment->workqueue);
}

static void
sched_exec_bucket_test_nonzero_to_zero_active_bit(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_CURRENT),
			0);
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_TRUE(test,
			  cpumask_test_cpu(rq->id, bucket->layout.active_rqs));
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_remove(projection, SCHED_EXEC_BUCKET_TEST_CURRENT),
			0);
	KUNIT_EXPECT_FALSE(test,
			   cpumask_test_cpu(rq->id, bucket->layout.active_rqs));
	KUNIT_EXPECT_EQ(test, rq->layout.active_projections, 0U);
}

static void
sched_exec_bucket_test_migration_success_remove_neutral_add(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *source, *destination;
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *bucket;
	unsigned int i;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 0),
			0);
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 1),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_bucket_create(environment, 1,
							     &bucket),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_prepare(environment, bucket, environment->rq[0],
						       &source),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_prepare(environment, bucket, environment->rq[1],
						       &destination),
			0);

	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(environment->workqueue, &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	for (i = 0; i < SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS; i++) {
		struct sched_exec_bucket_test_proj *from, *to;

		from = i & 1 ? destination : source;
		to = i & 1 ? source : destination;
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_add(from, SCHED_EXEC_BUCKET_TEST_QUEUED),
				0);
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_remove(from, SCHED_EXEC_BUCKET_TEST_QUEUED),
				0);
		KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_total(from), 0U);
		KUNIT_EXPECT_FALSE(test,
				   cpumask_test_cpu(from->rq->id,
						    bucket->layout.active_rqs));
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_add(to, SCHED_EXEC_BUCKET_TEST_QUEUED),
				0);
		KUNIT_EXPECT_EQ(test,
				sched_exec_bucket_test_remove(to, SCHED_EXEC_BUCKET_TEST_QUEUED),
				0);
	}
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_total(source), 0U);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_total(destination), 0U);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_migration_destination_capacity_failure(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *source, *projection;
	struct sched_exec_bucket_test_bucket *source_bucket, *bucket;
	unsigned int i;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 0),
			0);
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 1),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_bucket_create(environment, 0,
							     &source_bucket),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_prepare(environment, source_bucket,
						       environment->rq[0],
						       &source),
			0);
	for (i = 1; i <= SCHED_EXEC_BUCKET_B_MAX; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_bucket_test_bucket_create(environment, i, &bucket),
				0);
		KUNIT_ASSERT_EQ(test,
				sched_exec_bucket_test_prepare(environment, bucket,
							       environment->rq[1],
							       &projection),
				0);
	}
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(source, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_remove(source, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	ret = sched_exec_bucket_test_prepare(environment, source_bucket,
					     environment->rq[1], &projection);
	KUNIT_EXPECT_EQ(test, ret, -ENOSPC);
	KUNIT_EXPECT_NULL(test, projection);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_total(source), 0U);
	KUNIT_EXPECT_FALSE(test, cpumask_test_cpu(0, source_bucket->layout.active_rqs));
	flush_workqueue(environment->workqueue);
}

static void sched_exec_bucket_test_cpu_online_publish_race(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_control control;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct task_struct *task;
	unsigned int i;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_bucket_create(environment, 1,
							     &bucket),
			0);
	task = sched_exec_bucket_test_start_control(&control, environment, bucket,
						    SCHED_EXEC_BUCKET_TEST_CONTROL_ONLINE, 0);
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&control.entered));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	complete(&control.release);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&control.done));
	KUNIT_EXPECT_EQ(test, control.result, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_prepare(environment, bucket, environment->rq[0],
						       &projection),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	flush_workqueue(environment->workqueue);

	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 1),
			0);
	for (i = 0; i < SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS; i++) {
		KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_rq_offline(environment, 1),
				0);
		KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_rq_online(environment, 1),
				0);
	}
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_cpu_offline_publish_race(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_control control;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	projection->gate_at_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&projection->worker_entered));
	task = sched_exec_bucket_test_start_control(&control, environment, bucket,
						    SCHED_EXEC_BUCKET_TEST_CONTROL_OFFLINE, 0);
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&control.entered));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	complete(&control.release);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&control.done));
	KUNIT_EXPECT_EQ(test, control.result, 0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket), 0);
	complete(&projection->worker_release);
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_FALSE(test, rq->layout.accepting);
	KUNIT_EXPECT_EQ(test, projection->layout.contributions, 0U);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_cpu_offline_worker_race(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	projection->gate_at_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_CURRENT),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&projection->worker_entered));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_rq_offline(environment, 0),
			0);
	complete(&projection->worker_release);
	flush_workqueue(environment->workqueue);
	KUNIT_EXPECT_FALSE(test, rq->layout.accepting);
	KUNIT_EXPECT_EQ(test, projection->layout.state,
			SCHED_EXEC_BUCKET_BLOCKED);
	KUNIT_EXPECT_FALSE(test, projection->layout.work_owned);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void sched_exec_bucket_test_retire_publisher_race(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_retire_thread retire;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct task_struct *task;
	unsigned int i;
	int ret;

	environment = sched_exec_bucket_test_env_create_default(test, &ret);
	KUNIT_ASSERT_NOT_NULL(test, environment);
	KUNIT_ASSERT_EQ(test, ret, 0);
	for (i = 0; i < SCHED_EXEC_BUCKET_TEST_STRESS_ITERATIONS; i++) {
		KUNIT_ASSERT_EQ(test,
				sched_exec_bucket_test_bucket_create(environment, i, &bucket),
				0);
		KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_retire(bucket), 0);
	}
	KUNIT_ASSERT_EQ(test, sched_exec_bucket_test_rq_online(environment, 0),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_bucket_create(environment, 1,
							     &bucket),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_prepare(environment, bucket, environment->rq[0],
						       &projection),
			0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	flush_workqueue(environment->workqueue);
	bucket->hold_retire_after_block = true;
	memset(&retire, 0, sizeof(retire));
	retire.bucket = bucket;
	init_completion(&retire.done);
	task = kthread_run(sched_exec_bucket_test_retire_thread_fn, &retire,
			   "sched_exec_bucket_retire");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&bucket->retire_blocked));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(bucket),
			-ESHUTDOWN);
	complete(&bucket->retire_release);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&retire.done));
	KUNIT_EXPECT_EQ(test, retire.result, 0);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_retire_worker_dequeue_rcu_reader_race(struct kunit *test)
{
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_reader_thread reader;
	struct sched_exec_bucket_test_retire_thread retire;
	struct sched_exec_bucket_test_proj *projection;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *rq;
	struct task_struct *reader_task, *retire_task;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &environment, &bucket, &rq,
					       &projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_registry_publish(environment,
								bucket),
			0);
	projection->gate_at_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(projection, SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&projection->worker_entered));

	memset(&reader, 0, sizeof(reader));
	reader.environment = environment;
	init_completion(&reader.entered);
	init_completion(&reader.done);
	atomic_set(&reader.release, 0);
	reader_task = kthread_run(sched_exec_bucket_test_reader_thread_fn,
				  &reader, "sched_exec_bucket_reader");
	KUNIT_ASSERT_FALSE(test, IS_ERR(reader_task));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&reader.entered));
	KUNIT_EXPECT_PTR_EQ(test, reader.seen, bucket);

	memset(&retire, 0, sizeof(retire));
	retire.bucket = bucket;
	init_completion(&retire.done);
	retire_task = kthread_run(sched_exec_bucket_test_retire_thread_fn,
				  &retire, "sched_exec_bucket_retire_rcu");
	KUNIT_ASSERT_FALSE(test, IS_ERR(retire_task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&bucket->retire_blocked));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&bucket->retire_cancel_started));
	complete(&projection->worker_release);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&bucket->retire_before_grace));
	KUNIT_EXPECT_FALSE(test, try_wait_for_completion(&retire.done));
	atomic_set(&reader.release, 1);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&reader.done));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&retire.done));
	KUNIT_EXPECT_EQ(test, retire.result, 0);
	KUNIT_EXPECT_EQ(test, environment->rcu_callbacks, 1U);
	KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
}

static void
sched_exec_bucket_test_cancel_pending_running_requeued(struct kunit *test)
{
	struct sched_exec_bucket_test_env *pending_environment;
	struct sched_exec_bucket_test_env *running_environment;
	struct sched_exec_bucket_test_env *requeue_environment;
	struct sched_exec_bucket_test_proj *pending_projection;
	struct sched_exec_bucket_test_proj *running_projection;
	struct sched_exec_bucket_test_proj *requeue_projection;
	struct sched_exec_bucket_test_retire_thread running_retire = {};
	struct sched_exec_bucket_test_retire_thread requeue_retire = {};
	struct sched_exec_bucket_test_gate_work *gate;
	struct sched_exec_bucket_test_bucket *pending_bucket;
	struct sched_exec_bucket_test_bucket *running_bucket;
	struct sched_exec_bucket_test_bucket *requeue_bucket;
	struct sched_exec_bucket_test_rq *rq;
	struct task_struct *task;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &pending_environment,
					       &pending_bucket, &rq,
					       &pending_projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	gate = sched_exec_bucket_test_gate_create(test);
	KUNIT_ASSERT_NOT_NULL(test, gate);
	KUNIT_ASSERT_TRUE(test, queue_work(pending_environment->workqueue,
					   &gate->work));
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&gate->entered));
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(pending_projection,
						   SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_retire(pending_bucket), 0);
	KUNIT_EXPECT_GE(test, pending_environment->cancel_pending, 1U);
	complete(&gate->release);
	KUNIT_EXPECT_TRUE(test, sched_exec_bucket_test_wait(&gate->done));

	ret = sched_exec_bucket_test_setup_one(test, &running_environment,
					       &running_bucket, &rq,
					       &running_projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	running_projection->gate_at_entry = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(running_projection,
						   SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test, sched_exec_bucket_test_wait(&running_projection->worker_entered));
	running_retire.bucket = running_bucket;
	init_completion(&running_retire.done);
	task = kthread_run(sched_exec_bucket_test_retire_thread_fn,
			   &running_retire, "sched_exec_bucket_cancel_running");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&running_bucket->retire_cancel_started));
	KUNIT_EXPECT_GE(test, running_environment->cancel_running, 1U);
	complete(&running_projection->worker_release);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&running_retire.done));
	KUNIT_EXPECT_EQ(test, running_retire.result, 0);

	ret = sched_exec_bucket_test_setup_one(test, &requeue_environment,
					       &requeue_bucket, &rq,
					       &requeue_projection);
	KUNIT_ASSERT_EQ(test, ret, 0);
	requeue_projection->gate_before_settle = true;
	KUNIT_ASSERT_EQ(test,
			sched_exec_bucket_test_add(requeue_projection,
						   SCHED_EXEC_BUCKET_TEST_QUEUED),
			0);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&requeue_projection->worker_before_settle));
	KUNIT_EXPECT_EQ(test, sched_exec_bucket_test_publish(requeue_bucket),
			0);
	requeue_retire.bucket = requeue_bucket;
	init_completion(&requeue_retire.done);
	task = kthread_run(sched_exec_bucket_test_retire_thread_fn,
			   &requeue_retire, "sched_exec_bucket_cancel_requeue");
	KUNIT_ASSERT_FALSE(test, IS_ERR(task));
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&requeue_bucket->retire_cancel_started));
	KUNIT_EXPECT_GE(test, requeue_environment->cancel_running, 1U);
	KUNIT_EXPECT_GE(test, requeue_environment->cancel_requeued, 1U);
	complete(&requeue_projection->worker_settle_release);
	KUNIT_ASSERT_TRUE(test,
			  sched_exec_bucket_test_wait(&requeue_retire.done));
	KUNIT_EXPECT_EQ(test, requeue_retire.result, 0);
}

static void sched_exec_bucket_test_allocation_fault_every_pre_runnable_site(struct kunit *test)
{
	static const enum sched_exec_bucket_test_alloc_site sites[] = {
		SCHED_EXEC_BUCKET_TEST_ALLOC_WORKQUEUE_CREATE,
		SCHED_EXEC_BUCKET_TEST_ALLOC_BUCKET_CONTROL,
		SCHED_EXEC_BUCKET_TEST_ALLOC_ACTIVE_RQ_CPUMASK,
		SCHED_EXEC_BUCKET_TEST_ALLOC_RQ_STATE,
		SCHED_EXEC_BUCKET_TEST_ALLOC_PROJECTION,
		SCHED_EXEC_BUCKET_TEST_ALLOC_XARRAY_RESERVE,
	};
	unsigned int i;

	for (i = 0; i < ARRAY_SIZE(sites); i++) {
		struct sched_exec_bucket_test_env *environment;
		struct sched_exec_bucket_test_proj *projection = NULL;
		struct sched_exec_bucket_test_bucket *bucket = NULL;
		int ret;

		environment = sched_exec_bucket_test_env_create(test, sites[i], &ret);
		KUNIT_ASSERT_NOT_NULL(test, environment);
		if (sites[i] == SCHED_EXEC_BUCKET_TEST_ALLOC_WORKQUEUE_CREATE) {
			KUNIT_EXPECT_EQ(test, ret, -ENOMEM);
			KUNIT_EXPECT_NULL(test, environment->workqueue);
			KUNIT_EXPECT_PTR_EQ(test, rcu_access_pointer(environment->registry),
					    NULL);
			continue;
		}
		KUNIT_ASSERT_EQ(test, ret, 0);

		switch (sites[i]) {
		case SCHED_EXEC_BUCKET_TEST_ALLOC_BUCKET_CONTROL:
		case SCHED_EXEC_BUCKET_TEST_ALLOC_ACTIVE_RQ_CPUMASK:
			ret = sched_exec_bucket_test_bucket_create(environment,
								   1, &bucket);
			KUNIT_EXPECT_EQ(test, ret, -ENOMEM);
			KUNIT_EXPECT_NULL(test, bucket);
			KUNIT_EXPECT_NULL(test, environment->buckets[0]);
			environment->fail_site =
				SCHED_EXEC_BUCKET_TEST_ALLOC_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_bucket_test_bucket_create(environment,
									     1, &bucket),
					0);
			break;
		case SCHED_EXEC_BUCKET_TEST_ALLOC_RQ_STATE:
			KUNIT_EXPECT_EQ(test,
					sched_exec_bucket_test_rq_online(environment, 0),
					-ENOMEM);
			KUNIT_EXPECT_NULL(test, environment->rq[0]);
			environment->fail_site =
				SCHED_EXEC_BUCKET_TEST_ALLOC_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_bucket_test_rq_online(environment, 0),
					0);
			break;
		case SCHED_EXEC_BUCKET_TEST_ALLOC_PROJECTION:
		case SCHED_EXEC_BUCKET_TEST_ALLOC_XARRAY_RESERVE:
			KUNIT_ASSERT_EQ(test,
					sched_exec_bucket_test_rq_online(environment, 0),
					0);
			KUNIT_ASSERT_EQ(test,
					sched_exec_bucket_test_bucket_create(environment,
									     1, &bucket),
					0);
			ret = sched_exec_bucket_test_prepare(environment, bucket,
							     environment->rq[0],
							     &projection);
			KUNIT_EXPECT_EQ(test, ret, -ENOMEM);
			KUNIT_EXPECT_NULL(test, projection);
			KUNIT_EXPECT_EQ(test, environment->rq[0]->slots, 0U);
			KUNIT_EXPECT_EQ(test,
					environment->rq[0]->layout.active_projections,
				0U);
			KUNIT_EXPECT_TRUE(test, cpumask_empty(bucket->layout.active_rqs));
			KUNIT_EXPECT_TRUE(test, xa_empty(&bucket->layout.projections));
			KUNIT_EXPECT_EQ(test, refcount_read(&bucket->layout.refs), 1U);
			environment->fail_site =
				SCHED_EXEC_BUCKET_TEST_ALLOC_NONE;
			KUNIT_EXPECT_EQ(test,
					sched_exec_bucket_test_prepare(environment,
								       bucket, environment->rq[0],
								       &projection),
				0);
			break;
		default:
			KUNIT_FAIL(test, "unexpected allocation site %u",
				   sites[i]);
			break;
		}
		KUNIT_EXPECT_EQ(test, environment->protocol_errors, 0U);
	}
}

static struct kunit_case sched_exec_bucket_test_cases[] = {
	KUNIT_CASE(sched_exec_bucket_test_bmax_0_1_63_64_and_65_reject),
	KUNIT_CASE(sched_exec_bucket_test_publish_empty_then_first_contribution),
	KUNIT_CASE(sched_exec_bucket_test_first_contribution_then_publish),
	KUNIT_CASE(sched_exec_bucket_test_rapid_republish_coalescing),
	KUNIT_CASE(sched_exec_bucket_test_worker_clear_vs_republish),
	KUNIT_CASE(sched_exec_bucket_test_queue_work_false_pending),
	KUNIT_CASE(sched_exec_bucket_test_queue_work_false_running),
	KUNIT_CASE(sched_exec_bucket_test_generation_saturation_blocked),
	KUNIT_CASE(sched_exec_bucket_test_queued_delayed_current_accounting),
	KUNIT_CASE(sched_exec_bucket_test_zero_to_nonzero_active_bit),
	KUNIT_CASE(sched_exec_bucket_test_nonzero_to_zero_active_bit),
	KUNIT_CASE(sched_exec_bucket_test_migration_success_remove_neutral_add),
	KUNIT_CASE(sched_exec_bucket_test_migration_destination_capacity_failure),
	KUNIT_CASE(sched_exec_bucket_test_cpu_online_publish_race),
	KUNIT_CASE(sched_exec_bucket_test_cpu_offline_publish_race),
	KUNIT_CASE(sched_exec_bucket_test_cpu_offline_worker_race),
	KUNIT_CASE(sched_exec_bucket_test_retire_publisher_race),
	KUNIT_CASE(sched_exec_bucket_test_retire_worker_dequeue_rcu_reader_race),
	KUNIT_CASE(sched_exec_bucket_test_cancel_pending_running_requeued),
	KUNIT_CASE(sched_exec_bucket_test_allocation_fault_every_pre_runnable_site),
	{}
};

static struct kunit_suite sched_exec_bucket_test_suite = {
	.name = "sched_exec_lease_bucket",
	.test_cases = sched_exec_bucket_test_cases,
};

kunit_test_suites(&sched_exec_bucket_test_suite);

#ifdef CONFIG_SCHED_EXEC_LEASE_BUCKET_MEASURE_KUNIT_TEST

#define SCHED_EXEC_BUCKET_MEASURE_WARMUP_PAIRS	256
#define SCHED_EXEC_BUCKET_MEASURE_PAIRS		10000
#define SCHED_EXEC_BUCKET_MEASURE_MAX		SCHED_EXEC_BUCKET_B_MAX
#define SCHED_EXEC_BUCKET_MEASURE_BASE_SLICE_NS	700000ULL

struct sched_exec_bucket_measure_stats {
	u64 minimum;
	u64 p50;
	u64 p95;
	u64 p99;
	u64 p999;
	u64 maximum;
};

struct sched_exec_bucket_measure_arrays {
	u64 *control;
	u64 *treatment;
	u64 *additional;
};

static void sched_exec_bucket_measure_kvfree(void *data)
{
	kvfree(data);
}

static u64 *sched_exec_bucket_measure_alloc_samples(struct kunit *test)
{
	u64 *samples;

	samples = kvmalloc_array(SCHED_EXEC_BUCKET_MEASURE_PAIRS,
				 sizeof(*samples), GFP_KERNEL);
	if (!samples)
		return NULL;
	if (kunit_add_action_or_reset(test,
				      sched_exec_bucket_measure_kvfree,
				      samples))
		return NULL;
	return samples;
}

static int
sched_exec_bucket_measure_arrays_init(struct kunit *test,
				      struct sched_exec_bucket_measure_arrays *arrays)
{
	arrays->control = sched_exec_bucket_measure_alloc_samples(test);
	arrays->treatment = sched_exec_bucket_measure_alloc_samples(test);
	arrays->additional = sched_exec_bucket_measure_alloc_samples(test);
	return arrays->control && arrays->treatment && arrays->additional ?
		0 : -ENOMEM;
}

static int sched_exec_bucket_measure_u64_cmp(const void *left,
					     const void *right)
{
	const u64 *a = left;
	const u64 *b = right;

	return *a < *b ? -1 : *a > *b;
}

static u64 sched_exec_bucket_measure_nearest_rank(const u64 *samples,
						  unsigned int numerator,
						  unsigned int denominator)
{
	unsigned int rank;

	rank = DIV_ROUND_UP(SCHED_EXEC_BUCKET_MEASURE_PAIRS * numerator,
			    denominator);
	return samples[rank - 1];
}

static struct sched_exec_bucket_measure_stats
sched_exec_bucket_measure_collect(u64 *samples)
{
	struct sched_exec_bucket_measure_stats stats;

	sort(samples, SCHED_EXEC_BUCKET_MEASURE_PAIRS, sizeof(*samples),
	     sched_exec_bucket_measure_u64_cmp, NULL);
	stats.minimum = samples[0];
	stats.p50 = sched_exec_bucket_measure_nearest_rank(samples, 50, 100);
	stats.p95 = sched_exec_bucket_measure_nearest_rank(samples, 95, 100);
	stats.p99 = sched_exec_bucket_measure_nearest_rank(samples, 99, 100);
	stats.p999 = sched_exec_bucket_measure_nearest_rank(samples, 999, 1000);
	stats.maximum = samples[SCHED_EXEC_BUCKET_MEASURE_PAIRS - 1];
	return stats;
}

static void
sched_exec_bucket_measure_additional(struct sched_exec_bucket_measure_arrays *arrays)
{
	unsigned int i;

	for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_PAIRS; i++)
		arrays->additional[i] =
			arrays->treatment[i] > arrays->control[i] ?
			arrays->treatment[i] - arrays->control[i] : 0;
}

static bool sched_exec_bucket_measure_entity_less(struct rb_node *node,
						  const struct rb_node *parent)
{
	struct sched_entity *entity =
		rb_entry(node, struct sched_entity, run_node);
	const struct sched_entity *entry =
		rb_entry(parent, struct sched_entity, run_node);

	return (s64)(entity->vruntime - entry->vruntime) < 0;
}

static void
sched_exec_bucket_measure_entity_add(struct rb_root_cached *root,
				     struct sched_entity *entity)
{
	rb_add_cached(&entity->run_node, root,
		      sched_exec_bucket_measure_entity_less);
}

static unsigned int
sched_exec_bucket_measure_tree_count(const struct rb_root_cached *root)
{
	struct rb_node *node;
	unsigned int count = 0;

	for (node = rb_first_cached(root); node; node = rb_next(node))
		count++;
	return count;
}

struct sched_exec_bucket_measure_proj_fixture {
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_bucket *bucket;
	struct sched_exec_bucket_test_rq *test_rq;
	struct sched_exec_bucket_test_proj *target;
	struct sched_exec_bucket_rq_projection *dummy;
	struct sched_exec_bucket_rq_projection
		*projection[SCHED_EXEC_BUCKET_MEASURE_MAX];
	struct rq *real_rq;
	unsigned int occupancy;
	unsigned int inner_runnable;
	unsigned int integrity_errors;
	bool raced;
	bool target_high;
};

static int
sched_exec_bucket_measure_projection_setup(struct kunit *test,
					   struct sched_exec_bucket_measure_proj_fixture *fixture)
{
	unsigned int i;
	int ret;

	ret = sched_exec_bucket_test_setup_one(test, &fixture->environment,
					       &fixture->bucket,
					       &fixture->test_rq,
					       &fixture->target);
	if (ret)
		return ret;
	fixture->dummy = kunit_kcalloc(test,
				       SCHED_EXEC_BUCKET_MEASURE_MAX - 1,
		sizeof(*fixture->dummy), GFP_KERNEL);
	fixture->real_rq = kunit_kzalloc(test, sizeof(*fixture->real_rq),
					 GFP_KERNEL);
	if (!fixture->dummy || !fixture->real_rq)
		return -ENOMEM;

	raw_spin_lock_init(&fixture->real_rq->__lock);
	fixture->projection[0] = &fixture->target->layout;
	for (i = 1; i < ARRAY_SIZE(fixture->projection); i++)
		fixture->projection[i] = &fixture->dummy[i - 1];
	return 0;
}

static void
sched_exec_bucket_measure_proj_cfg(struct sched_exec_bucket_measure_proj_fixture
	*fixture,
	unsigned int occupancy, unsigned int inner_runnable, bool raced)
{
	struct cfs_rq *outer = &fixture->test_rq->layout.outer_cfs_rq;
	unsigned int i;

	outer->tasks_timeline = RB_ROOT_CACHED;
	outer->nr_queued = occupancy;
	fixture->occupancy = occupancy;
	fixture->inner_runnable = inner_runnable;
	fixture->raced = raced;
	fixture->target_high = false;
	for (i = 0; i < ARRAY_SIZE(fixture->projection); i++) {
		struct sched_exec_bucket_rq_projection *projection =
			fixture->projection[i];

		memset(&projection->inner_cfs_rq, 0,
		       sizeof(projection->inner_cfs_rq));
		memset(&projection->outer_entity, 0,
		       sizeof(projection->outer_entity));
		RB_CLEAR_NODE(&projection->outer_entity.run_node);
		if (i >= occupancy)
			continue;
		projection->outer_entity.vruntime = i ? i * 8 : 1;
		if (!i)
			projection->inner_cfs_rq.nr_queued = inner_runnable;
		sched_exec_bucket_measure_entity_add(&outer->tasks_timeline,
						     &projection->outer_entity);
	}
}

static void
sched_exec_bucket_measure_projection_reset(struct sched_exec_bucket_measure_proj_fixture
	*fixture)
{
	fixture->bucket->layout.generation = 100;
	fixture->bucket->layout.state = SCHED_EXEC_BUCKET_STALE;
	fixture->test_rq->layout.accepting = 1;
	fixture->target->layout.desired_generation = 100;
	fixture->target->layout.observed_generation = 99;
	fixture->target->layout.state = SCHED_EXEC_BUCKET_STALE;
	fixture->target->requeue_required = false;
}

static u64
sched_exec_bucket_measure_projection_sample(struct sched_exec_bucket_measure_proj_fixture
	*fixture,
	bool treatment)
{
	struct rb_root_cached *root =
		&fixture->test_rq->layout.outer_cfs_rq.tasks_timeline;
	struct sched_entity *entity = &fixture->target->layout.outer_entity;
	unsigned long flags;
	u64 start, end;
	u64 target_generation = fixture->bucket->layout.generation;

	local_irq_save(flags);
	start = local_clock();
	raw_spin_rq_lock(fixture->real_rq);
	raw_spin_lock(&fixture->bucket->layout.membership_lock);
	if (fixture->raced) {
		fixture->bucket->layout.generation++;
		fixture->target->layout.desired_generation =
			fixture->bucket->layout.generation;
	}
	if (treatment) {
		rb_erase_cached(&entity->run_node, root);
		RB_CLEAR_NODE(&entity->run_node);
		fixture->target_high = !fixture->target_high;
		entity->vruntime = fixture->target_high ?
			fixture->occupancy * 8 + 1 : 1;
		sched_exec_bucket_measure_entity_add(root, entity);
		sched_exec_bucket_test_update_one_locked(fixture->target,
							 target_generation);
		if (fixture->raced)
			fixture->target->requeue_required = true;
	} else {
		barrier();
	}
	raw_spin_unlock(&fixture->bucket->layout.membership_lock);
	raw_spin_rq_unlock(fixture->real_rq);
	end = local_clock();
	local_irq_restore(flags);

	if (unlikely(end < start)) {
		fixture->integrity_errors++;
		return 0;
	}
	return end - start;
}

static void
sched_exec_bucket_measure_proj_pair(struct sched_exec_bucket_measure_proj_fixture
	*fixture,
	unsigned int index, struct sched_exec_bucket_measure_arrays *arrays,
	bool record)
{
	u64 control, treatment;

	if (index & 1) {
		sched_exec_bucket_measure_projection_reset(fixture);
		treatment = sched_exec_bucket_measure_projection_sample(fixture,
									true);
		sched_exec_bucket_measure_projection_reset(fixture);
		control = sched_exec_bucket_measure_projection_sample(fixture,
								      false);
	} else {
		sched_exec_bucket_measure_projection_reset(fixture);
		control = sched_exec_bucket_measure_projection_sample(fixture,
								      false);
		sched_exec_bucket_measure_projection_reset(fixture);
		treatment = sched_exec_bucket_measure_projection_sample(fixture,
									true);
	}
	if (record) {
		arrays->control[index] = control;
		arrays->treatment[index] = treatment;
	}
}

static bool
sched_exec_bucket_measure_projection_rejected(const struct sched_exec_bucket_measure_stats
	*additional)
{
	return additional->p99 > 5000 || additional->p999 > 25000 ||
		additional->maximum > 50000 ||
		additional->maximum >= SCHED_EXEC_BUCKET_MEASURE_BASE_SLICE_NS;
}

static void sched_exec_bucket_measure_projection_case(struct kunit *test)
{
	static const unsigned int occupancies[] = { 1, 8, 32, 64 };
	static const unsigned int inner_counts[] = { 0, 1, 64, 4096 };
	struct sched_exec_bucket_measure_proj_fixture fixture = {};
	struct sched_exec_bucket_measure_arrays arrays = {};
	unsigned int rejected_cells = 0;
	unsigned int row_count = 0;
	unsigned int o, n, race, i;
	int ret;

	ret = sched_exec_bucket_measure_projection_setup(test, &fixture);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_bucket_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (o = 0; o < ARRAY_SIZE(occupancies); o++) {
		for (n = 0; n < ARRAY_SIZE(inner_counts); n++) {
			for (race = 0; race < 2; race++) {
				struct rb_root_cached *root;
				struct sched_exec_bucket_measure_stats control;
				struct sched_exec_bucket_measure_stats treatment;
				struct sched_exec_bucket_measure_stats additional;
				bool rejected;

				sched_exec_bucket_measure_proj_cfg(&fixture,
								   occupancies[o], inner_counts[n],
					race);
				root = &fixture.test_rq->layout.outer_cfs_rq.tasks_timeline;
				KUNIT_ASSERT_EQ(test,
						sched_exec_bucket_measure_tree_count(root),
					occupancies[o]);
				for (i = 0;
				     i < SCHED_EXEC_BUCKET_MEASURE_WARMUP_PAIRS; i++)
					sched_exec_bucket_measure_proj_pair(&fixture,
									    i, &arrays, false);
				for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_PAIRS; i++) {
					sched_exec_bucket_measure_proj_pair(&fixture,
									    i, &arrays, true);
					if (!(i & 255))
						cond_resched();
				}
				sched_exec_bucket_measure_additional(&arrays);
				control = sched_exec_bucket_measure_collect(arrays.control);
				treatment =
					sched_exec_bucket_measure_collect(arrays.treatment);
				additional =
					sched_exec_bucket_measure_collect(arrays.additional);
				rejected =
					sched_exec_bucket_measure_projection_rejected(&additional);
				rejected_cells += rejected;
				row_count++;
				kunit_info(test,
					   "E4_RESULT family=one_projection occupancy=%u inner=%u generation=%s samples=%u control_min=%llu control_p50=%llu control_p95=%llu control_p99=%llu control_p999=%llu control_max=%llu treatment_min=%llu treatment_p50=%llu treatment_p95=%llu treatment_p99=%llu treatment_p999=%llu treatment_max=%llu additional_min=%llu additional_p50=%llu additional_p95=%llu additional_p99=%llu additional_p999=%llu additional_max=%llu gate=%s",
					   occupancies[o], inner_counts[n],
					   race ? "raced" : "stable",
					   SCHED_EXEC_BUCKET_MEASURE_PAIRS,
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
					   rejected ? "reject" : "pass");
			}
		}
	}
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	KUNIT_EXPECT_EQ(test, row_count, 32U);
	kunit_info(test,
		   "E4_SUMMARY family=one_projection rows=%u rejected_cells=%u harness_errors=%u",
		   row_count, rejected_cells, fixture.integrity_errors);
}

struct sched_exec_bucket_measure_hotplug_fixture {
	struct sched_exec_bucket_test_env *environment;
	struct sched_exec_bucket_test_rq *test_rq;
	struct sched_exec_bucket_test_bucket
		*bucket[SCHED_EXEC_BUCKET_MEASURE_MAX];
	struct sched_exec_bucket_test_proj
		*projection[SCHED_EXEC_BUCKET_MEASURE_MAX];
	struct rq *real_rq;
	unsigned int integrity_errors;
};

static int
sched_exec_bucket_measure_hotplug_setup(struct kunit *test,
					struct sched_exec_bucket_measure_hotplug_fixture *fixture)
{
	unsigned int i;
	int ret;

	fixture->environment =
		sched_exec_bucket_test_env_create_default(test, &ret);
	if (!fixture->environment || ret)
		return ret ?: -ENOMEM;
	ret = sched_exec_bucket_test_rq_online(fixture->environment, 0);
	if (ret)
		return ret;
	fixture->test_rq = fixture->environment->rq[0];
	fixture->real_rq = kunit_kzalloc(test, sizeof(*fixture->real_rq),
					 GFP_KERNEL);
	if (!fixture->real_rq)
		return -ENOMEM;
	raw_spin_lock_init(&fixture->real_rq->__lock);

	for (i = 0; i < ARRAY_SIZE(fixture->bucket); i++) {
		ret = sched_exec_bucket_test_bucket_create(fixture->environment,
							   i + 1,
						   &fixture->bucket[i]);
		if (ret)
			return ret;
		ret = sched_exec_bucket_test_prepare(fixture->environment,
						     fixture->bucket[i], fixture->test_rq,
			&fixture->projection[i]);
		if (ret)
			return ret;
	}
	return 0;
}

static void
sched_exec_bucket_measure_hotplug_prepare(struct sched_exec_bucket_measure_hotplug_fixture *fixture,
					  unsigned int occupancy)
{
	unsigned int i;

	fixture->test_rq->layout.accepting = 1;
	fixture->test_rq->layout.active_projections = occupancy;
	for (i = 0; i < ARRAY_SIZE(fixture->bucket); i++) {
		struct sched_exec_bucket_test_bucket *bucket = fixture->bucket[i];
		struct sched_exec_bucket_test_proj *projection =
			fixture->projection[i];
		bool active = i < occupancy;

		bucket->layout.state = active ? SCHED_EXEC_BUCKET_STALE :
			SCHED_EXEC_BUCKET_FRESH;
		refcount_set(&bucket->layout.refs, active ? 2 : 1);
		if (active)
			cpumask_set_cpu(0, bucket->layout.active_rqs);
		else
			cpumask_clear_cpu(0, bucket->layout.active_rqs);
		memset(projection->contribution, 0,
		       sizeof(projection->contribution));
		projection->contribution[SCHED_EXEC_BUCKET_TEST_QUEUED] =
			active;
		projection->layout.contributions = active;
		projection->task_refs = active;
		projection->contribution_refs = active;
		projection->layout.state = active ? SCHED_EXEC_BUCKET_STALE :
			SCHED_EXEC_BUCKET_FRESH;
		projection->layout.work_owned = 0;
		projection->pending = false;
		projection->running = false;
		projection->requeue_required = false;
		refcount_set(&projection->layout.refs, active ? 3 : 1);
	}
}

static u64
sched_exec_bucket_measure_hotplug_sample(struct sched_exec_bucket_measure_hotplug_fixture *fixture,
					 unsigned int occupancy, bool treatment)
{
	unsigned long flags;
	u64 start, end;
	unsigned int i;

	local_irq_save(flags);
	start = local_clock();
	raw_spin_rq_lock(fixture->real_rq);
	fixture->test_rq->layout.accepting = 0;
	for (i = 0; i < occupancy; i++) {
		raw_spin_lock(&fixture->bucket[i]->layout.membership_lock);
		if (treatment) {
			sched_exec_bucket_test_settle_one_locked(fixture->projection[i]);
			fixture->projection[i]->layout.state =
				SCHED_EXEC_BUCKET_BLOCKED;
		} else {
			barrier();
		}
		raw_spin_unlock(&fixture->bucket[i]->layout.membership_lock);
	}
	raw_spin_rq_unlock(fixture->real_rq);
	end = local_clock();
	local_irq_restore(flags);

	if (unlikely(end < start)) {
		fixture->integrity_errors++;
		return 0;
	}
	return end - start;
}

static void
sched_exec_bucket_measure_hotplug_pair(struct sched_exec_bucket_measure_hotplug_fixture *fixture,
				       unsigned int occupancy, unsigned int index,
	struct sched_exec_bucket_measure_arrays *arrays, bool record)
{
	u64 control, treatment;

	if (index & 1) {
		sched_exec_bucket_measure_hotplug_prepare(fixture, occupancy);
		treatment = sched_exec_bucket_measure_hotplug_sample(fixture,
								     occupancy, true);
		sched_exec_bucket_measure_hotplug_prepare(fixture, occupancy);
		control = sched_exec_bucket_measure_hotplug_sample(fixture,
								   occupancy, false);
	} else {
		sched_exec_bucket_measure_hotplug_prepare(fixture, occupancy);
		control = sched_exec_bucket_measure_hotplug_sample(fixture,
								   occupancy, false);
		sched_exec_bucket_measure_hotplug_prepare(fixture, occupancy);
		treatment = sched_exec_bucket_measure_hotplug_sample(fixture,
								     occupancy, true);
	}
	if (record) {
		arrays->control[index] = control;
		arrays->treatment[index] = treatment;
	}
}

static bool
sched_exec_bucket_measure_hotplug_rejected(const struct sched_exec_bucket_measure_stats *additional)
{
	return additional->p99 > 25000 || additional->maximum > 50000 ||
		additional->maximum >= SCHED_EXEC_BUCKET_MEASURE_BASE_SLICE_NS;
}

static void sched_exec_bucket_measure_hotplug_case(struct kunit *test)
{
	static const unsigned int occupancies[] = { 0, 1, 8, 32, 64 };
	struct sched_exec_bucket_measure_hotplug_fixture fixture = {};
	struct sched_exec_bucket_measure_arrays arrays = {};
	unsigned int rejected_cells = 0;
	unsigned int row_count = 0;
	unsigned int o, i;
	int ret;

	ret = sched_exec_bucket_measure_hotplug_setup(test, &fixture);
	KUNIT_ASSERT_EQ(test, ret, 0);
	ret = sched_exec_bucket_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (o = 0; o < ARRAY_SIZE(occupancies); o++) {
		struct sched_exec_bucket_measure_stats control;
		struct sched_exec_bucket_measure_stats treatment;
		struct sched_exec_bucket_measure_stats additional;
		bool rejected;

		for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_WARMUP_PAIRS; i++)
			sched_exec_bucket_measure_hotplug_pair(&fixture,
							       occupancies[o], i, &arrays, false);
		for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_PAIRS; i++) {
			sched_exec_bucket_measure_hotplug_pair(&fixture,
							       occupancies[o], i, &arrays, true);
			if (!(i & 255))
				cond_resched();
		}
		sched_exec_bucket_measure_additional(&arrays);
		control = sched_exec_bucket_measure_collect(arrays.control);
		treatment = sched_exec_bucket_measure_collect(arrays.treatment);
		additional = sched_exec_bucket_measure_collect(arrays.additional);
		rejected = sched_exec_bucket_measure_hotplug_rejected(&additional);
		rejected_cells += rejected;
		row_count++;
		kunit_info(test,
			   "E4_RESULT family=hotplug occupancy=%u samples=%u control_min=%llu control_p50=%llu control_p95=%llu control_p99=%llu control_p999=%llu control_max=%llu treatment_min=%llu treatment_p50=%llu treatment_p95=%llu treatment_p99=%llu treatment_p999=%llu treatment_max=%llu additional_min=%llu additional_p50=%llu additional_p95=%llu additional_p99=%llu additional_p999=%llu additional_max=%llu gate=%s",
			   occupancies[o], SCHED_EXEC_BUCKET_MEASURE_PAIRS,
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
			   rejected ? "reject" : "pass");
	}
	sched_exec_bucket_measure_hotplug_prepare(&fixture, 0);
	KUNIT_EXPECT_EQ(test, fixture.integrity_errors, 0U);
	KUNIT_EXPECT_EQ(test, row_count, 5U);
	kunit_info(test,
		   "E4_SUMMARY family=hotplug rows=%u rejected_cells=%u harness_errors=%u",
		   row_count, rejected_cells, fixture.integrity_errors);
}

struct sched_exec_bucket_measure_fanout_fixture;

struct sched_exec_bucket_measure_fanout_projection {
	struct sched_exec_bucket_test_proj test;
	struct sched_exec_bucket_test_rq test_rq;
	struct rq *real_rq;
	struct sched_exec_bucket_measure_fanout_fixture *fixture;
	u64 target_generation;
	bool treatment;
};

struct sched_exec_bucket_measure_fanout_fixture {
	struct sched_exec_bucket_test_bucket bucket;
	struct sched_exec_bucket_measure_fanout_projection
		*projection[SCHED_EXEC_BUCKET_MEASURE_MAX];
	struct workqueue_struct *workqueue;
	struct completion complete;
	atomic_t remaining;
	unsigned int integrity_errors;
};

static void sched_exec_bucket_measure_fanout_worker(struct work_struct *work)
{
	struct sched_exec_bucket_test_proj *test_projection =
		container_of(work, struct sched_exec_bucket_test_proj,
			     layout.work);
	struct sched_exec_bucket_measure_fanout_projection *projection =
		container_of(test_projection,
			     struct sched_exec_bucket_measure_fanout_projection,
			     test);
	struct sched_exec_bucket_measure_fanout_fixture *fixture =
		projection->fixture;
	unsigned long flags;

	if (projection->treatment) {
		raw_spin_rq_lock_irqsave(projection->real_rq, flags);
		raw_spin_lock(&fixture->bucket.layout.membership_lock);
		sched_exec_bucket_test_update_one_locked(&projection->test,
							 projection->target_generation);
		projection->test.layout.work_owned = 0;
		refcount_dec(&projection->test.layout.refs);
		raw_spin_unlock(&fixture->bucket.layout.membership_lock);
		raw_spin_rq_unlock_irqrestore(projection->real_rq, flags);
	} else {
		raw_spin_lock(&fixture->bucket.layout.membership_lock);
		barrier();
		projection->test.layout.work_owned = 0;
		refcount_dec(&projection->test.layout.refs);
		raw_spin_unlock(&fixture->bucket.layout.membership_lock);
	}

	if (atomic_dec_and_test(&fixture->remaining)) {
		raw_spin_lock(&fixture->bucket.layout.membership_lock);
		fixture->bucket.layout.state = SCHED_EXEC_BUCKET_FRESH;
		raw_spin_unlock(&fixture->bucket.layout.membership_lock);
		complete(&fixture->complete);
	}
}

static void sched_exec_bucket_measure_fanout_cleanup(void *data)
{
	struct sched_exec_bucket_measure_fanout_fixture *fixture = data;

	if (fixture->workqueue) {
		flush_workqueue(fixture->workqueue);
		destroy_workqueue(fixture->workqueue);
		fixture->workqueue = NULL;
	}
	free_cpumask_var(fixture->bucket.layout.active_rqs);
	xa_destroy(&fixture->bucket.layout.projections);
}

static struct sched_exec_bucket_measure_fanout_fixture *
sched_exec_bucket_measure_fanout_setup(struct kunit *test)
{
	struct sched_exec_bucket_measure_fanout_fixture *fixture;
	unsigned int i;

	fixture = kunit_kzalloc(test, sizeof(*fixture), GFP_KERNEL);
	if (!fixture)
		return NULL;
	raw_spin_lock_init(&fixture->bucket.layout.membership_lock);
	refcount_set(&fixture->bucket.layout.refs, 1);
	fixture->bucket.layout.state = SCHED_EXEC_BUCKET_STALE;
	fixture->bucket.layout.generation = 1;
	xa_init(&fixture->bucket.layout.projections);
	if (!zalloc_cpumask_var(&fixture->bucket.layout.active_rqs,
				GFP_KERNEL)) {
		xa_destroy(&fixture->bucket.layout.projections);
		return NULL;
	}
	fixture->workqueue = alloc_workqueue("sched_exec_bucket_measure_wq",
					     WQ_UNBOUND | WQ_HIGHPRI | WQ_MEM_RECLAIM, 0);
	if (!fixture->workqueue) {
		free_cpumask_var(fixture->bucket.layout.active_rqs);
		xa_destroy(&fixture->bucket.layout.projections);
		return NULL;
	}
	if (kunit_add_action_or_reset(test,
				      sched_exec_bucket_measure_fanout_cleanup,
				      fixture))
		return NULL;
	init_completion(&fixture->complete);

	for (i = 0; i < ARRAY_SIZE(fixture->projection); i++) {
		struct sched_exec_bucket_measure_fanout_projection *projection;

		projection = kunit_kzalloc(test, sizeof(*projection), GFP_KERNEL);
		if (!projection)
			return NULL;
		projection->real_rq = kunit_kzalloc(test,
						    sizeof(*projection->real_rq), GFP_KERNEL);
		if (!projection->real_rq)
			return NULL;
		raw_spin_lock_init(&projection->real_rq->__lock);
		raw_spin_lock_init(&projection->test_rq.lock);
		projection->test_rq.id = i;
		projection->test_rq.layout.initialized = 1;
		projection->test_rq.layout.accepting = 1;
		projection->test.bucket = &fixture->bucket;
		projection->test.rq = &projection->test_rq;
		projection->test.layout.bucket = &fixture->bucket.layout;
		projection->test.layout.cpu = i;
		projection->test.layout.state = SCHED_EXEC_BUCKET_STALE;
		refcount_set(&projection->test.layout.refs, 1);
		projection->fixture = fixture;
		INIT_WORK(&projection->test.layout.work,
			  sched_exec_bucket_measure_fanout_worker);
		fixture->projection[i] = projection;
	}
	return fixture;
}

static void
sched_exec_bucket_measure_fanout_prepare(struct sched_exec_bucket_measure_fanout_fixture *fixture,
					 unsigned int active_rqs, bool treatment)
{
	unsigned int i;

	raw_spin_lock(&fixture->bucket.layout.membership_lock);
	fixture->bucket.layout.state = SCHED_EXEC_BUCKET_STALE;
	cpumask_clear(fixture->bucket.layout.active_rqs);
	for (i = 0; i < ARRAY_SIZE(fixture->projection); i++) {
		struct sched_exec_bucket_measure_fanout_projection *projection =
			fixture->projection[i];

		projection->treatment = treatment;
		projection->test.layout.work_owned = 0;
		projection->test.layout.state = SCHED_EXEC_BUCKET_STALE;
		projection->test.layout.observed_generation =
			fixture->bucket.layout.generation;
		projection->test.layout.desired_generation =
			fixture->bucket.layout.generation;
		refcount_set(&projection->test.layout.refs, 1);
		if (i < active_rqs)
			cpumask_set_cpu(i, fixture->bucket.layout.active_rqs);
	}
	raw_spin_unlock(&fixture->bucket.layout.membership_lock);
}

static u64
sched_exec_bucket_measure_fanout_sample(struct sched_exec_bucket_measure_fanout_fixture *fixture,
					unsigned int active_rqs, bool treatment)
{
	cpumask_t snapshot;
	u64 start, end;
	unsigned int cpu;
	long waited;

	reinit_completion(&fixture->complete);
	atomic_set(&fixture->remaining, active_rqs);
	start = local_clock();
	raw_spin_lock(&fixture->bucket.layout.membership_lock);
	fixture->bucket.layout.generation++;
	fixture->bucket.layout.state = SCHED_EXEC_BUCKET_STALE;
	cpumask_copy(&snapshot, fixture->bucket.layout.active_rqs);
	for_each_cpu(cpu, &snapshot) {
		struct sched_exec_bucket_measure_fanout_projection *projection =
			fixture->projection[cpu];

		projection->target_generation = fixture->bucket.layout.generation;
		projection->test.layout.desired_generation =
			fixture->bucket.layout.generation;
		projection->test.layout.work_owned = 1;
		refcount_inc(&projection->test.layout.refs);
	}
	raw_spin_unlock(&fixture->bucket.layout.membership_lock);

	for_each_cpu(cpu, &snapshot) {
		struct sched_exec_bucket_measure_fanout_projection *projection =
			fixture->projection[cpu];

		projection->treatment = treatment;
		if (!queue_work(fixture->workqueue,
				&projection->test.layout.work)) {
			fixture->integrity_errors++;
			raw_spin_lock(&fixture->bucket.layout.membership_lock);
			projection->test.layout.work_owned = 0;
			refcount_dec(&projection->test.layout.refs);
			raw_spin_unlock(&fixture->bucket.layout.membership_lock);
			if (atomic_dec_and_test(&fixture->remaining))
				complete(&fixture->complete);
		}
	}
	waited = wait_for_completion_timeout(&fixture->complete,
					     SCHED_EXEC_BUCKET_TEST_TIMEOUT);
	end = local_clock();
	if (!waited)
		fixture->integrity_errors++;
	flush_workqueue(fixture->workqueue);
	if (unlikely(end < start)) {
		fixture->integrity_errors++;
		return 0;
	}
	return end - start;
}

static void
sched_exec_bucket_measure_fanout_pair(struct sched_exec_bucket_measure_fanout_fixture *fixture,
				      unsigned int active_rqs, unsigned int index,
	struct sched_exec_bucket_measure_arrays *arrays, bool record)
{
	u64 control, treatment;

	if (index & 1) {
		sched_exec_bucket_measure_fanout_prepare(fixture, active_rqs, true);
		treatment = sched_exec_bucket_measure_fanout_sample(fixture,
								    active_rqs, true);
		sched_exec_bucket_measure_fanout_prepare(fixture, active_rqs,
							 false);
		control = sched_exec_bucket_measure_fanout_sample(fixture,
								  active_rqs, false);
	} else {
		sched_exec_bucket_measure_fanout_prepare(fixture, active_rqs,
							 false);
		control = sched_exec_bucket_measure_fanout_sample(fixture,
								  active_rqs, false);
		sched_exec_bucket_measure_fanout_prepare(fixture, active_rqs, true);
		treatment = sched_exec_bucket_measure_fanout_sample(fixture,
								    active_rqs, true);
	}
	if (record) {
		arrays->control[index] = control;
		arrays->treatment[index] = treatment;
	}
}

static bool
sched_exec_bucket_measure_fanout_rejected(const struct sched_exec_bucket_measure_stats *treatment)
{
	return treatment->p99 > 10000000 ||
		treatment->maximum > 100000000;
}

static void sched_exec_bucket_measure_fanout_case(struct kunit *test)
{
	static const unsigned int active_rqs[] = { 1, 2, 8, 32, 64 };
	struct sched_exec_bucket_measure_fanout_fixture *fixture;
	struct sched_exec_bucket_measure_arrays arrays = {};
	unsigned int rejected_cells = 0;
	unsigned int row_count = 0;
	unsigned int a, i;
	int ret;

	KUNIT_ASSERT_GE(test, (unsigned int)nr_cpu_ids,
			SCHED_EXEC_BUCKET_MEASURE_MAX);
	fixture = sched_exec_bucket_measure_fanout_setup(test);
	KUNIT_ASSERT_NOT_NULL(test, fixture);
	ret = sched_exec_bucket_measure_arrays_init(test, &arrays);
	KUNIT_ASSERT_EQ(test, ret, 0);

	for (a = 0; a < ARRAY_SIZE(active_rqs); a++) {
		struct sched_exec_bucket_measure_stats control;
		struct sched_exec_bucket_measure_stats treatment;
		struct sched_exec_bucket_measure_stats additional;
		bool rejected;

		for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_WARMUP_PAIRS; i++)
			sched_exec_bucket_measure_fanout_pair(fixture,
							      active_rqs[a], i, &arrays, false);
		for (i = 0; i < SCHED_EXEC_BUCKET_MEASURE_PAIRS; i++) {
			sched_exec_bucket_measure_fanout_pair(fixture,
							      active_rqs[a], i, &arrays, true);
			if (!(i & 255))
				cond_resched();
		}
		sched_exec_bucket_measure_additional(&arrays);
		control = sched_exec_bucket_measure_collect(arrays.control);
		treatment = sched_exec_bucket_measure_collect(arrays.treatment);
		additional = sched_exec_bucket_measure_collect(arrays.additional);
		rejected = sched_exec_bucket_measure_fanout_rejected(&treatment);
		rejected_cells += rejected;
		row_count++;
		kunit_info(test,
			   "E4_RESULT family=fanout active_rqs=%u samples=%u control_min=%llu control_p50=%llu control_p95=%llu control_p99=%llu control_p999=%llu control_max=%llu treatment_min=%llu treatment_p50=%llu treatment_p95=%llu treatment_p99=%llu treatment_p999=%llu treatment_max=%llu additional_min=%llu additional_p50=%llu additional_p95=%llu additional_p99=%llu additional_p999=%llu additional_max=%llu gate=%s",
			   active_rqs[a], SCHED_EXEC_BUCKET_MEASURE_PAIRS,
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
			   rejected ? "reject" : "pass");
	}
	KUNIT_EXPECT_EQ(test, fixture->integrity_errors, 0U);
	KUNIT_EXPECT_EQ(test, row_count, 5U);
	kunit_info(test,
		   "E4_SUMMARY family=fanout rows=%u rejected_cells=%u harness_errors=%u",
		   row_count, rejected_cells, fixture->integrity_errors);
}

static struct kunit_case sched_exec_bucket_measure_test_cases[] = {
	KUNIT_CASE(sched_exec_bucket_measure_projection_case),
	KUNIT_CASE(sched_exec_bucket_measure_hotplug_case),
	KUNIT_CASE(sched_exec_bucket_measure_fanout_case),
	{}
};

static struct kunit_suite sched_exec_bucket_measure_test_suite = {
	.name = "sched_exec_lease_bucket_measure",
	.test_cases = sched_exec_bucket_measure_test_cases,
};

kunit_test_suites(&sched_exec_bucket_measure_test_suite);

#endif /* CONFIG_SCHED_EXEC_LEASE_BUCKET_MEASURE_KUNIT_TEST */

#endif /* CONFIG_SCHED_EXEC_LEASE_BUCKET_KUNIT_TEST */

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
