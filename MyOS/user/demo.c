#include <stdint.h>
#include "lib/syscall.h"

static const char success_message[] =
    "Ring 3: ELF loader and user runtime are working.\n";
static const char failure_message[] =
    "Ring 3: user pointer validation failed.\n";

int main(void)
{
    const char *invalid = (const char *)(uintptr_t)0x8000003000ULL;
    myos_mouse_state_t mouse;

    if (myos_write(invalid, 1) != -1 ||
        myos_mouse_get((myos_mouse_state_t *)(uintptr_t)0x8000003000ULL) != -1) {
        (void)myos_write(failure_message, sizeof(failure_message) - 1);
        return 1;
    }

    (void)myos_write(success_message, sizeof(success_message) - 1);
    (void)myos_get_ticks();
    (void)myos_get_uptime();
    (void)myos_key_poll();
    (void)myos_mouse_get(&mouse);
    return 0;
}
