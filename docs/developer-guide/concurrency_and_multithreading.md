# C++ Concurrency and Multithreading

Give concurrent work an owner, a completion path, and an explicit policy for shared state. Design shutdown alongside startup so workers can finish or stop before their dependencies are destroyed.

## Minimum acceptable standard

- **Thread ownership.** Identify who starts, stops, and joins each worker. Objects a worker borrows must remain valid until its last use.
- **Shared state.** Synchronize conflicting access to shared mutable data. State which mutex, atomic operation, or transfer of ownership protects it.
- **Cancellation and completion.** Define what happens to pending work and how callers observe success, failure, or cancellation.
- **API guarantees.** Document blocking, concurrent access, reentrancy, and callback execution context where they affect the caller.

See the [Core C++ Guidelines](core_guidelines.md) and the [concurrency rules in the C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines#S-concurrency).

## Thread ownership and shutdown

| Decision | Rule |
| --- | --- |
| Who manages the worker? | Prefer an owned, joining thread or an existing task facility. Use `std::jthread` for a scoped C++20 worker and avoid detaching threads (CP.23, CP.25, CP.26). |
| What can it access? | Initialize its dependencies before starting it. Pass data by value when practical. Keep borrowed data alive until the worker finishes using it (CP.31). |
| How does it stop? | Define who closes the work source or requests cancellation, and how any blocked worker wakes up. |
| When can resources be destroyed? | Join before destroying the data and synchronization objects the worker can access. Release locks the worker needs before joining. |
| How are failures delivered? | Catch task exceptions at the thread boundary and report them through the chosen result or error channel. An exception escaping a thread entry function terminates the program. |

A joinable `std::jthread` requests stop and then joins in its destructor. When shutdown must **drain** accepted work, close the input and join explicitly so destruction does not request cancellation first. See the [C++ rules for `std::jthread`](https://eel.is/c++draft/thread.jthread.cons).

## Cooperative cancellation

- **Propagate a stop token.** Pass `std::stop_token` to long-running work that can stop. Check it at safe points, such as between jobs or before starting another expensive operation.
- **Plan for blocking operations.** Use a stop-aware wait, a timeout, or the blocking API's cancellation mechanism. A stop request alone does not interrupt arbitrary I/O or a plain condition-variable wait.
- **Define what stops.** State whether cancellation discards queued work, lets in-flight work finish, or asks in-flight work to stop at its next safe point. Preserve invariants and release resources on each path.
- **Report cancellation consistently.** Use the operation's documented cancellation outcome. Completion and cancellation can race, so define what callers may observe when work finishes before the worker sees the stop request.

## Synchronization and reentrancy

| Need | Use |
| --- | --- |
| Protect shared data or an invariant across several fields | A mutex kept with the data it guards (CP.50). Use a named `std::lock_guard` for scope-based locking or `std::unique_lock` when a wait must release and reacquire it (CP.20, CP.44). |
| Acquire several mutexes together | `std::scoped_lock` for the whole set (CP.21). When locks must be acquired separately, use a consistent order. |
| Update an independent counter or flag | `std::atomic` when a single atomic operation expresses the requirement. Use a mutex for compound invariants. Choose weaker memory ordering only with a documented reason. |
| Wait until protected state changes | A predicate-based condition-variable wait (CP.42). Check or change the condition under its mutex. Use the stop-token overload of `std::condition_variable_any::wait` when the wait must respond to cancellation. |
| Initialize a shared resource once | `std::call_once` with a shared `std::once_flag`, or a function-local static when initialization belongs to that object. If a `call_once` initializer throws, another call can retry it. |

- **Keep critical sections short (CP.43).** Hold the lock for the entire protected operation. Move independent work, blocking I/O, and waits for other tasks outside the critical section where possible.
- **Release locks before callbacks (CP.22).** Unknown code can call back into the object or acquire other locks. Prepare data under the lock, then invoke the callback after releasing it.
- **Document concurrent access.** State whether concurrent calls are allowed on the same instance, require separate instances, or need caller-side synchronization.
- **Document reentrancy.** State whether an operation can be entered again before it returns, including from a callback it invokes on the same thread.

See the C++ rules for [interruptible waits](https://eel.is/c++draft/thread.condition.condvarany) and [one-time initialization](https://eel.is/c++draft/thread.once.callonce).

## Producer-consumer queues

| Part | Responsibility |
| --- | --- |
| **Producer** | Enqueue work under the queue's synchronization and notify a waiting consumer. Define what happens when the queue is closed or reaches capacity. |
| **Consumer** | Wait for work, closure, or cancellation. Remove work under the lock and process it after releasing the lock. |
| **Owner** | Stop accepting work, wake waiters, and decide whether to drain or cancel pending work. Join workers before destroying the queue. |

### A queue that can drain or stop

- **Drain.** `close()` rejects new work and wakes consumers. Already accepted work remains available until the queue is empty.
- **Cancel.** A consumer that observes a stop request stops taking work even if items remain queued. This example lets work already taken proceed.
- **Capacity.** This example uses an unbounded queue.

```cpp
#include <condition_variable>
#include <stop_token>
#include <optional>
#include <mutex>
#include <queue>

class JobQueue
{
public:
    bool push(int job)
    {
        {
            const std::lock_guard lock(m_mutex);
            if (m_closed) {
                return false;
            }

            m_jobs.push(job);
        }
        m_ready.notify_one();
        return true;
    }

    std::optional<int> take(std::stop_token stop)
    {
        std::unique_lock lock(m_mutex);
        m_ready.wait(lock, stop, [this] {
            return m_closed || !m_jobs.empty();
        });

        if (stop.stop_requested() || m_jobs.empty()) {
            return std::nullopt;
        }

        const int job { m_jobs.front() };
        m_jobs.pop();
        return job;
    }

    void close()
    {
        {
            const std::lock_guard lock(m_mutex);
            m_closed = true;
        }
        m_ready.notify_all();
    }

private:
    std::mutex m_mutex;
    std::condition_variable_any m_ready;
    std::queue<int> m_jobs;
    bool m_closed { false };
};
```

Declare the queue before the worker so it stays alive until the worker joins. The explicit join below lets the worker drain the closed queue without a stop request from the `std::jthread` destructor.

```cpp
#include <thread>

void processJob(int job) noexcept;

void runJobs()
{
    JobQueue jobs;
    std::jthread worker([&jobs](std::stop_token stop) {
        while (const auto job = jobs.take(stop)) {
            processJob(*job);
        }
    });

    jobs.push(1);
    jobs.push(2);
    jobs.close();
    worker.join();
}
```

## One-time asynchronous results

| Outcome | Producer | Consumer |
| --- | --- | --- |
| Success | Complete the `std::promise<T>` once with `set_value`. | Retrieve the result through `std::future<T>::get()`. |
| Task failure | Catch the exception and call `set_exception(std::current_exception())`. | Handle the exception rethrown by `get()` according to the API's error policy. |
| Cooperative cancellation | Complete the promise with the documented cancellation result or exception. | Handle it as an explicit outcome. |
| Producer abandons an unfinished promise | Destruction of the unfulfilled promise makes the shared state ready with `broken_promise`. | Handle `std::future_error` and inspect its error code for `std::future_errc::broken_promise` when recovery depends on it. Treat it as a completion failure. |

- Obtain the future before handing the promise to a worker. Make one producer responsible for fulfilling it.
- Call `get()` only where blocking is acceptable, outside locks the producer might need. A `std::future` supplies the result channel. Thread ownership and joining are separate responsibilities.

See the [C++ rules for future shared state](https://eel.is/c++draft/futures.state).

```cpp
#include <exception>
#include <utility>
#include <cstddef>
#include <future>
#include <thread>

std::size_t loadRecordCount();
void prepareReport();

std::size_t prepareReportAndGetCount()
{
    std::promise<std::size_t> completion;
    std::future<std::size_t> result = completion.get_future();

    std::jthread worker([completion = std::move(completion)]() mutable {
        try {
            completion.set_value(loadRecordCount());
        } catch (...) {
            completion.set_exception(std::current_exception());
        }
    });

    prepareReport();
    return result.get();
}
```

## Related guides

| Guide | When to consult it |
| --- | --- |
| [1. Core guidelines](core_guidelines.md) | Keeping mutation local and assigning ownership |
| [3. Documentation](documentation.md) | Describing blocking, thread safety, reentrancy, and cancellation |
| [5. Interfaces and public API design](interfaces_and_public_api_design.md) | Designing observable outcomes and failure contracts |
| [6. Functions and lambdas](functions_and_lambdas.md) | Choosing captures and keeping callback dependencies alive |
| [8. Resource management](resource_management.md) | Applying RAII to locks and worker-owned resources |
| [10. Safety and defensive programming](safety_and_defensive_programming.md) | Preserving invariants and validating inputs on error paths |
