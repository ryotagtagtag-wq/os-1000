#include "user.h"

void main(void) {
    for (;;) {
        __asm__ __volatile__("wfi");
    }
}
