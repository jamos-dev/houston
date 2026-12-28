/* Houston - Initial user stack */

#ifndef HOUSTON_USER_STACK_H
#define HOUSTON_USER_STACK_H

#include "arch/i386/paging.h"

#define USER_STACK_TOP    PAGING_USER_END
#define USER_STACK_PAGES  2u
#define USER_STACK_SIZE   (USER_STACK_PAGES * PAGING_PAGE_SIZE)
#define USER_STACK_BOTTOM (USER_STACK_TOP - USER_STACK_SIZE)
#define USER_STACK_GUARD  (USER_STACK_BOTTOM - PAGING_PAGE_SIZE)

/* Boot only, with paging active and interrupts disabled. Requires an empty
 * directory slot. On success the zeroed stack stays mapped for kernel lifetime.
 */
bool user_stack_init(void);

#endif /* HOUSTON_USER_STACK_H */
