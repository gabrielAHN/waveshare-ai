/* The one runtime hook sparkles_kernels.S can reach: Blood traps here on a NULL buffer. */
#include <stdint.h>
#include <stdlib.h>
void __blood_trap_assertion_failed_id(const void *id, int32_t detail);
void __blood_trap_assertion_failed_id(const void *id, int32_t detail) {
  (void)id;
  (void)detail;
  abort();
}
