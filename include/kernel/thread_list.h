#ifndef HOUSTON_THREAD_LIST_H
#define HOUSTON_THREAD_LIST_H

#include <stdbool.h>
#include "kernel/thread.h"

/* Initialize with {0}. The caller owns the threads and serializes access.
 * A thread may belong to only one list. Traverse from head via next. */
struct thread_list {
    struct thread *head;
    struct thread *tail;
};

/* Return false for NULL arguments, duplicate insertion or absent removal. */
bool thread_list_append(struct thread_list *list, struct thread *thread);
bool thread_list_remove(struct thread_list *list, struct thread *thread);

#endif /* HOUSTON_THREAD_LIST_H */
