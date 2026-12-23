#include "kernel/tests/thread_list_test.h"
#include "kernel/thread_list.h"
#include "kernel/console/printk.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        printk("[thread list] FAIL at line %u\n", (unsigned)__LINE__); \
        return; \
    } \
} while (0)

void thread_list_run_tests(void)
{
    struct thread_list list = {0};
    struct thread a = {0}, b = {0}, c = {0};

    CHECK(sizeof(struct thread) == 32);
    CHECK(offsetof(struct thread, saved_esp) == 4);
    CHECK(offsetof(struct thread, next) == 28);
    CHECK(!thread_list_append(NULL, &a));
    CHECK(!thread_list_append(&list, NULL));
    CHECK(!thread_list_remove(NULL, &a));
    CHECK(!thread_list_remove(&list, NULL));
    CHECK(!thread_list_remove(&list, &a));
    CHECK(!list.head && !list.tail);

    CHECK(thread_list_append(&list, &a));
    CHECK(list.head == &a && list.tail == &a && !a.next);
    CHECK(!thread_list_append(&list, &a));
    CHECK(thread_list_append(&list, &b));
    CHECK(thread_list_append(&list, &c));
    CHECK(!thread_list_append(&list, &b));
    CHECK(!thread_list_append(&list, &c));
    CHECK(list.head == &a && a.next == &b && b.next == &c);
    CHECK(list.tail == &c && !c.next);

    CHECK(thread_list_remove(&list, &b));
    CHECK(!thread_list_remove(&list, &b));
    CHECK(a.next == &c && !b.next && list.tail == &c);
    CHECK(thread_list_append(&list, &b));
    CHECK(thread_list_remove(&list, &a));
    CHECK(!a.next && list.head == &c && c.next == &b);
    CHECK(thread_list_remove(&list, &b));
    CHECK(list.head == &c && list.tail == &c && !c.next);
    CHECK(thread_list_remove(&list, &c));
    CHECK(!list.head && !list.tail);
    printk("[thread list] PASS\n");
}
