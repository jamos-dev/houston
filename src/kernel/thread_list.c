#include "kernel/thread_list.h"

bool thread_list_append(struct thread_list *list, struct thread *thread)
{
    /* Every member except the tail has a successor. */
    if (!list || !thread || thread->next || list->tail == thread) {
        return false;
    }

    if (list->tail) {
        list->tail->next = thread;
    } else {
        list->head = thread;
    }
    list->tail = thread;
    return true;
}

bool thread_list_remove(struct thread_list *list, struct thread *thread)
{
    struct thread *previous = NULL;

    if (!list || !thread) {
        return false;
    }

    for (struct thread *current = list->head; current; current = current->next) {
        if (current == thread) {
            if (previous) {
                previous->next = current->next;
            } else {
                list->head = current->next;
            }
            if (list->tail == current) {
                list->tail = previous;
            }
            current->next = NULL;
            return true;
        }
        previous = current;
    }
    return false;
}
