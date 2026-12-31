/* Native lock witness only: genuine libgpg-error API + native musl pthread.
 * No direct pthread_cancel call/reference: the optional old -u control must
 * obtain that genuine provider solely from its explicit linker flag. */
#define _GNU_SOURCE 1
#include <errno.h>
#include <gpg-error.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "DUNIT_GPGLCK_FAIL line=%d condition=%s\n", __LINE__, #x); fflush(stderr); _Exit(1); } } while (0)

static gpgrt_lock_t lock = GPGRT_LOCK_INITIALIZER;
static atomic_int holder_ready, contender_busy, contender_started, contender_entered, inside;
static int shared_value;

static uint64_t monotonic_millis(void)
{
    struct timespec t;
    CHECK(clock_gettime(CLOCK_MONOTONIC, &t) == 0);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}

static void pause_ms(long ms)
{
    struct timespec t = { .tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000 };
    while (nanosleep(&t, &t) < 0)
        CHECK(errno == EINTR);
}

static void wait_true(const atomic_int *flag)
{
    const uint64_t start = monotonic_millis();
    while (!atomic_load_explicit(flag, memory_order_acquire)) {
        CHECK(monotonic_millis() - start < 10000);
        pause_ms(1);
    }
}

static void *holder(void *unused)
{
    (void)unused;
    CHECK(gpgrt_lock_lock(&lock) == 0);
    CHECK(atomic_exchange_explicit(&inside, 1, memory_order_acq_rel) == 0);
    shared_value = 0x13572468;
    atomic_store_explicit(&holder_ready, 1, memory_order_release);
    wait_true(&contender_busy);
    wait_true(&contender_started);
    /* Keep a real owner in the critical section while contender attempts a
     * blocking lock. A no-op implementation already fails exact trylock. */
    pause_ms(100);
    CHECK(!atomic_load_explicit(&contender_entered, memory_order_acquire));
    CHECK(atomic_load_explicit(&inside, memory_order_acquire) == 1);
    CHECK(shared_value == 0x13572468);
    shared_value = 0x24681357;
    CHECK(atomic_exchange_explicit(&inside, 0, memory_order_acq_rel) == 1);
    CHECK(gpgrt_lock_unlock(&lock) == 0);
    return (void *)(uintptr_t)0x1171;
}

static void *contender(void *unused)
{
    (void)unused;
    wait_true(&holder_ready);
    gpg_err_code_t attempt = gpgrt_lock_trylock(&lock);
    CHECK(attempt == GPG_ERR_EBUSY);
    atomic_store_explicit(&contender_busy, 1, memory_order_release);
    atomic_store_explicit(&contender_started, 1, memory_order_release);
    CHECK(gpgrt_lock_lock(&lock) == 0);
    CHECK(atomic_exchange_explicit(&inside, 1, memory_order_acq_rel) == 0);
    CHECK(shared_value == 0x24681357);
    atomic_store_explicit(&contender_entered, 1, memory_order_release);
    shared_value = 0x25252525;
    CHECK(atomic_exchange_explicit(&inside, 0, memory_order_acq_rel) == 1);
    CHECK(gpgrt_lock_unlock(&lock) == 0);
    return (void *)(uintptr_t)0x2292;
}

int main(void)
{
    /* Exercise every real mutex entry separately. This models the real
     * selected engine already referencing native mutex providers strongly;
     * there is no dummy linker-only mutex symbol or fake implementation. */
    pthread_mutex_t direct;
    CHECK(pthread_mutex_init(&direct, NULL) == 0);
    CHECK(pthread_mutex_lock(&direct) == 0);
    CHECK(pthread_mutex_trylock(&direct) == EBUSY);
    CHECK(pthread_mutex_unlock(&direct) == 0);
    CHECK(pthread_mutex_destroy(&direct) == 0);
    puts("DUNIT_GPGLCK actual native direct mutex init/lock/busy/unlock/destroy");
    CHECK(gpgrt_lock_init(&lock) == 0);
    pthread_t a, b;
    CHECK(pthread_create(&a, NULL, holder, NULL) == 0);
    wait_true(&holder_ready);
    CHECK(pthread_create(&b, NULL, contender, NULL) == 0);
    CHECK(!pthread_equal(a,b));
    void *x = NULL, *y = NULL;
    CHECK(pthread_join(a, &x) == 0 && x == (void *)(uintptr_t)0x1171);
    CHECK(pthread_join(b, &y) == 0 && y == (void *)(uintptr_t)0x2292);
    CHECK(atomic_load(&contender_busy) == 1 && atomic_load(&contender_entered) == 1);
    CHECK(atomic_load(&inside) == 0 && shared_value == 0x25252525);
    CHECK(gpgrt_lock_destroy(&lock) == 0);
    printf("DUNIT_GPGLCK_PASS actual gpgrt busy=%d blocked-until-release shared=%08x two-threads-joined\n", GPG_ERR_EBUSY, (unsigned)shared_value);
    return 0;
}
