#include "process.h"
#include "test_framework.h"
#include "time.h"

static volatile uint32_t worker_iterations;
static volatile uint32_t stop_worker;
static volatile uint32_t block_result;

static void process_test_worker(void)
{
    while (stop_worker == 0u) {
        worker_iterations++;
    }
    block_result = (uint32_t)process_block_current();
}

static bool test_preemptive_context_switch(void)
{
    worker_iterations = 0u;
    stop_worker = 0u;
    block_result = 1u;

    process_t* worker = process_create_on_node(
        process_get_current(), 0u, process_test_worker);
    if (worker == NULL) {
        return false;
    }

    uint64_t deadline = timer_get_ticks() + 100u;
    uint32_t attempts = 10000000u;
    while (worker_iterations < 100u && timer_get_ticks() < deadline &&
        attempts-- != 0u) {
        __asm__ volatile("" : : : "memory");
    }
    bool was_scheduled = worker_iterations >= 100u;

    stop_worker = 1u;
    deadline = timer_get_ticks() + 100u;
    attempts = 10000000u;
    while (worker->state != PROCESS_BLOCKED &&
        timer_get_ticks() < deadline && attempts-- != 0u) {
        __asm__ volatile("" : : : "memory");
    }
    bool blocked = worker->state == PROCESS_BLOCKED;
    bool woke = blocked && process_wake(worker) == 0;

    deadline = timer_get_ticks() + 100u;
    attempts = 10000000u;
    while (worker->state != PROCESS_TERMINATED &&
        timer_get_ticks() < deadline && attempts-- != 0u) {
        __asm__ volatile("" : : : "memory");
    }
    bool terminated = worker->state == PROCESS_TERMINATED;
    bool destroyed = terminated && process_destroy(worker->pid) == 0;

    return was_scheduled && blocked && woke && block_result == 0u &&
        terminated && destroyed;
}

void register_process_tests(void)
{
    test_suite_t* suite = create_test_suite("process", NULL, NULL);
    add_test_case(suite, "preemptive_context_switch",
        "Preempts, blocks, wakes, and reclaims a kernel process",
        test_preemptive_context_switch);
    register_test_suite(suite);
}

REGISTER_TEST_SUITE(register_process_tests)
