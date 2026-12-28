// LVGL allocates and frees several small blocks for every single thing it draws. The system heap takes about a third of the
// frame time for that (locking), so while a frame is being rendered small blocks come from this little pool instead.
#include "lvgl.h"
#include <stdlib.h>
static constexpr int N = 16, SZ = 256; static uint8_t pool[N][SZ] __attribute__((aligned(8))); static uint32_t used = 0; static bool on = false;
uint32_t memMiss = 0, memHit = 0;               // statistics for the "stat" command
void mem_render(bool r) { on = r; }
static inline int slot(void *p) { size_t d = (uint8_t *)p - pool[0]; return d < sizeof pool ? (int)(d / SZ) : -1; }
extern "C" {
void lv_mem_init(void) {} void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void *, size_t) { return nullptr; } void lv_mem_remove_pool(lv_mem_pool_t) {}
void *LV_ATTRIBUTE_FAST_MEM lv_malloc_core(size_t n) {
  if (on && n <= SZ) { uint32_t f = ~used & ((1u << N) - 1); if (f) { int i = __builtin_ctz(f); used |= 1u << i; memHit++; return pool[i]; } }
  if (on) memMiss++; return malloc(n);
}
void LV_ATTRIBUTE_FAST_MEM lv_free_core(void *p) { int i = slot(p); if (i >= 0) used &= ~(1u << i); else free(p); }
void *lv_realloc_core(void *p, size_t n) {
  int i = p ? slot(p) : -1; if (i < 0) return realloc(p, n); if (n <= SZ) return p;
  void *q = malloc(n); if (q) { lv_memcpy(q, p, SZ); used &= ~(1u << i); } return q;
}
void lv_mem_monitor_core(lv_mem_monitor_t *) {} lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}
